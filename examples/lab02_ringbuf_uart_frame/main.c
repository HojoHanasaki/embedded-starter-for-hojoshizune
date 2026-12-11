/**
 * Lab 02: 无锁环形缓冲区（RingBuffer）+ 抗粘包/断包帧协议解析器（CRC-16/CCITT）
 *
 * 教学目标（对应第 4 章）：
 *   1. 实现 2 的幂长度无锁 SPSC RingBuffer（模拟 UART ISR 写、主循环读）
 *   2. 实现逐字节帧协议解析状态机：[0xAA 0x55][CMD][LEN][PAYLOAD...][CRC16_H CRC16_L]
 *   3. 验证噪声前缀、伪帧头 (AA AA 55)、分片断包、连续粘包、单 bit 篡改拦截
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RB_SIZE          256U /* 必须为 2 的幂 */
#define RB_MASK          (RB_SIZE - 1U)
#define MAX_PAYLOAD_LEN  64U

static int s_failures = 0;

static void check(bool cond, const char *desc)
{
    if (cond) {
        printf("  [ OK ] %s\n", desc);
    } else {
        printf("  [FAIL] %s\n", desc);
        s_failures++;
    }
}

/* -------------------------------------------------------------------------- */
/* 1. 环形缓冲区（SPSC：单生产者写 head，单消费者读 tail）                    */
/* -------------------------------------------------------------------------- */

typedef struct {
    uint8_t           buf[RB_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} ringbuf_t;

static void rb_init(ringbuf_t *rb)
{
    rb->head = 0U;
    rb->tail = 0U;
}

static bool rb_push(ringbuf_t *rb, uint8_t byte)
{
    uint16_t next = (uint16_t)((rb->head + 1U) & RB_MASK);
    if (next == rb->tail) {
        return false; /* 缓冲区满，丢弃防覆盖未读数据 */
    }
    rb->buf[rb->head] = byte;
    rb->head = next;
    return true;
}

static bool rb_pop(ringbuf_t *rb, uint8_t *out)
{
    if (rb->head == rb->tail) {
        return false; /* 空 */
    }
    *out = rb->buf[rb->tail];
    rb->tail = (uint16_t)((rb->tail + 1U) & RB_MASK);
    return true;
}

/* -------------------------------------------------------------------------- */
/* 2. CRC-16/CCITT-FALSE (Poly=0x1021, Init=0xFFFF)                           */
/* -------------------------------------------------------------------------- */

static uint16_t crc16_ccitt(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int b = 0; b < 8; b++) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1) ^ 0x1021U);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

/* -------------------------------------------------------------------------- */
/* 3. 帧封包与逐字节解析状态机                                                */
/* -------------------------------------------------------------------------- */

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[MAX_PAYLOAD_LEN];
} demo_frame_t;

static size_t frame_encode(uint8_t *out, uint8_t cmd, const uint8_t *payload, uint8_t len)
{
    out[0] = 0xAAU;
    out[1] = 0x55U;
    out[2] = cmd;
    out[3] = len;
    if (len > 0U) {
        memcpy(&out[4], payload, len);
    }
    /* CRC 覆盖 [CMD, LEN, PAYLOAD...] */
    uint16_t crc = crc16_ccitt(&out[2], (size_t)len + 2U);
    out[4U + len] = (uint8_t)(crc >> 8);
    out[5U + len] = (uint8_t)(crc & 0xFFU);
    return (size_t)len + 6U;
}

typedef enum {
    PS_SOF0 = 0,
    PS_SOF1,
    PS_CMD,
    PS_LEN,
    PS_PAYLOAD,
    PS_CRC_H,
    PS_CRC_L
} parser_state_t;

typedef struct {
    parser_state_t st;
    demo_frame_t   cur;
    uint8_t        idx;
    uint8_t        crc_buf[2U + MAX_PAYLOAD_LEN];
    uint16_t       rx_crc;
    uint32_t       ok_count;
    uint32_t       crc_err_count;
} frame_parser_t;

static void parser_init(frame_parser_t *p)
{
    memset(p, 0, sizeof(*p));
    p->st = PS_SOF0;
}

/* 每喂入 1 字节调用一次；返回 true 表示解析到一帧合法完整帧并写入 out */
static bool parser_feed(frame_parser_t *p, uint8_t b, demo_frame_t *out)
{
    switch (p->st) {
        case PS_SOF0:
            if (b == 0xAAU) {
                p->st = PS_SOF1;
            }
            break;

        case PS_SOF1:
            if (b == 0x55U) {
                p->st = PS_CMD;
            } else if (b == 0xAAU) {
                /* 关键边界：遇到 0xAA 0xAA 0x55 时保持在 PS_SOF1，不丢下一帧！ */
                p->st = PS_SOF1;
            } else {
                p->st = PS_SOF0;
            }
            break;

        case PS_CMD:
            p->cur.cmd = b;
            p->crc_buf[0] = b;
            p->st = PS_LEN;
            break;

        case PS_LEN:
            if (b > MAX_PAYLOAD_LEN) {
                p->st = PS_SOF0; /* 非法超长帧直接丢弃防溢出 */
            } else {
                p->cur.len = b;
                p->crc_buf[1] = b;
                p->idx = 0U;
                p->st = (b == 0U) ? PS_CRC_H : PS_PAYLOAD;
            }
            break;

        case PS_PAYLOAD:
            p->cur.payload[p->idx] = b;
            p->crc_buf[2U + p->idx] = b;
            p->idx++;
            if (p->idx >= p->cur.len) {
                p->st = PS_CRC_H;
            }
            break;

        case PS_CRC_H:
            p->rx_crc = (uint16_t)((uint16_t)b << 8);
            p->st = PS_CRC_L;
            break;

        case PS_CRC_L: {
            p->rx_crc |= b;
            p->st = PS_SOF0;
            uint16_t calc = crc16_ccitt(p->crc_buf, (size_t)p->cur.len + 2U);
            if (calc == p->rx_crc) {
                p->ok_count++;
                *out = p->cur;
                return true;
            }
            p->crc_err_count++;
            break;
        }
    }
    return false;
}

int main(void)
{
    printf("=== Lab 02: Lock-free RingBuffer & UART Frame Protocol ===\n");

    ringbuf_t rb;
    frame_parser_t parser;
    rb_init(&rb);
    parser_init(&parser);

    /* 构造 3 个测试帧：帧 1 正常，帧 2 故意篡改 1 bit，帧 3 紧跟粘包 */
    uint8_t wire[256];
    size_t pos = 0U;

    /* 注入垃圾噪声 + 伪帧头 0xAA 0xAA（紧接真帧头 0xAA 0x55） */
    const uint8_t noise[] = {0x00U, 0xFFU, 0x12U, 0xAAU};
    memcpy(&wire[pos], noise, sizeof(noise));
    pos += sizeof(noise);

    const uint8_t p1[] = {'H', 'E', 'L', 'L', 'O'};
    pos += frame_encode(&wire[pos], 0x10U, p1, (uint8_t)sizeof(p1));

    /* 帧 2：编码后故意翻转负载的 1 个 bit */
    const uint8_t p2[] = {0x01U, 0x02U, 0x03U};
    size_t f2_start = pos;
    pos += frame_encode(&wire[pos], 0x20U, p2, (uint8_t)sizeof(p2));
    wire[f2_start + 4U] ^= 0x01U;

    /* 帧 3：紧贴帧 2 末尾（测试坏帧后的粘包瞬时自恢复） */
    const uint8_t p3[] = {0xDEU, 0xADU, 0xBEU, 0xEFU};
    pos += frame_encode(&wire[pos], 0x30U, p3, (uint8_t)sizeof(p3));

    /* 模拟 UART 中断按每次 3 字节分片（断包）写入 RingBuffer，主循环逐字节消费 */
    demo_frame_t got[4];
    int got_cnt = 0;
    size_t sent = 0U;

    while (sent < pos) {
        size_t chunk = (pos - sent >= 3U) ? 3U : (pos - sent);
        for (size_t i = 0; i < chunk; i++) {
            check(rb_push(&rb, wire[sent++]), "ISR 写入 RingBuffer");
        }
        uint8_t b = 0U;
        while (rb_pop(&rb, &b)) {
            demo_frame_t f;
            if (parser_feed(&parser, b, &f)) {
                if (got_cnt < 4) {
                    got[got_cnt++] = f;
                }
            }
        }
    }

    check(got_cnt == 2, "噪声+粘包+断包+坏帧混合流中精确解出 2 个合法帧");
    check(parser.crc_err_count == 1U, "单 bit 篡改帧被 CRC-16 精准拦截");
    check((got[0].cmd == 0x10U) && (got[0].len == 5U) &&
          (memcmp(got[0].payload, "HELLO", 5U) == 0),
          "帧 1 穿透 0xAA 伪帧头并完整还原 HELLO");
    check((got[1].cmd == 0x30U) && (got[1].len == 4U) &&
          (got[1].payload[0] == 0xDEU) && (got[1].payload[3] == 0xEFU),
          "坏帧之后紧跟的粘包帧 3 自动重同步并还原");

    printf("\nResult: %s (%d failure(s))\n", s_failures == 0 ? "ALL PASS" : "FAILED", s_failures);
    return s_failures == 0 ? 0 : 1;
}
