/**
 * Lab 04: 掉电安全存储（A/B 双扇区 + 先写正文后写魔数头 + CRC-32 校验）
 *
 * 教学目标（对应第 6 章）：
 *   1. 理解 Flash“只能从 1 写 0、必须先按扇区擦成 0xFF”的物理约束
 *   2. 演示 A/B 双槽位交替写入与“先写数据、最后提交魔数头”顺序
 *   3. 故意在写入第 2 版配置中途模拟“拉闸断电”，证明重启后可 100% 无损恢复第 1 版配置
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SECTOR_SIZE   4096U
#define SLOT_A_ADDR   0x0000U
#define SLOT_B_ADDR   0x1000U
#define FLASH_BYTES   (SECTOR_SIZE * 2U)
#define CFG_MAGIC     0x53464731UL /* "SFG1" */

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
/* 1. 模拟 NOR Flash（强制遵守物理规则：擦除变 0xFF，写入只能把 1 改 0）      */
/* -------------------------------------------------------------------------- */

static uint8_t s_flash[FLASH_BYTES];
static int     s_power_cut_after_writes = -1; /* >=0 时模拟写入中途断电 */

static void sim_flash_init(void)
{
    memset(s_flash, 0xFF, sizeof(s_flash));
    s_power_cut_after_writes = -1;
}

static bool sim_flash_erase_sector(uint32_t addr)
{
    if ((addr % SECTOR_SIZE) != 0U || (addr + SECTOR_SIZE) > FLASH_BYTES) {
        return false;
    }
    memset(&s_flash[addr], 0xFF, SECTOR_SIZE);
    return true;
}

static bool sim_flash_write(uint32_t addr, const void *src, uint32_t len)
{
    if ((addr + len) > FLASH_BYTES) {
        return false;
    }
    const uint8_t *p = (const uint8_t *)src;
    for (uint32_t i = 0; i < len; i++) {
        if (s_power_cut_after_writes == 0) {
            return false; /* 模拟写入中途突然掉电！ */
        }
        if (s_power_cut_after_writes > 0) {
            s_power_cut_after_writes--;
        }
        /* NOR Flash 物理特性：只能与操作（1 -> 0） */
        s_flash[addr + i] &= p[i];
    }
    return true;
}

static void sim_flash_read(uint32_t addr, void *dst, uint32_t len)
{
    memcpy(dst, &s_flash[addr], len);
}

/* -------------------------------------------------------------------------- */
/* 2. 标准 IEEE 802.3 CRC-32                                                  */
/* -------------------------------------------------------------------------- */

static uint32_t crc32_ieee(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1UL);
            crc = (crc >> 1) ^ (0xEDB88320UL & mask);
        }
    }
    return ~crc;
}

/* -------------------------------------------------------------------------- */
/* 3. A/B 双槽位掉电安全配置管理（全部使用虚构教学字段与 RFC 保留 IP）        */
/* -------------------------------------------------------------------------- */

typedef struct {
    char     server_ip[24];   /* RFC 5737 示例地址，如 192.0.2.10 */
    uint16_t server_port;
    uint16_t sample_period_ms;
    char     wifi_ssid[24];   /* 示例：YOUR_WIFI_SSID */
} device_cfg_t;

typedef struct {
    uint32_t magic;
    uint32_t seq;
    uint32_t payload_len;
    uint32_t payload_crc32;
} slot_header_t;

static bool read_valid_slot(uint32_t slot_addr, slot_header_t *hdr, device_cfg_t *cfg)
{
    sim_flash_read(slot_addr, hdr, (uint32_t)sizeof(*hdr));
    if ((hdr->magic != CFG_MAGIC) || (hdr->payload_len != sizeof(*cfg))) {
        return false;
    }
    sim_flash_read(slot_addr + (uint32_t)sizeof(*hdr), cfg, (uint32_t)sizeof(*cfg));
    uint32_t calc = crc32_ieee(cfg, sizeof(*cfg));
    return calc == hdr->payload_crc32;
}

static bool cfg_load(device_cfg_t *out, uint32_t *out_seq)
{
    slot_header_t ha, hb;
    device_cfg_t ca, cb;
    bool va = read_valid_slot(SLOT_A_ADDR, &ha, &ca);
    bool vb = read_valid_slot(SLOT_B_ADDR, &hb, &cb);

    if (va && vb) {
        if ((int32_t)(hb.seq - ha.seq) > 0) {
            *out = cb;
            *out_seq = hb.seq;
        } else {
            *out = ca;
            *out_seq = ha.seq;
        }
        return true;
    }
    if (va) {
        *out = ca;
        *out_seq = ha.seq;
        return true;
    }
    if (vb) {
        *out = cb;
        *out_seq = hb.seq;
        return true;
    }
    return false;
}

static bool cfg_save(const device_cfg_t *cfg)
{
    slot_header_t ha, hb;
    device_cfg_t dummy;
    bool va = read_valid_slot(SLOT_A_ADDR, &ha, &dummy);
    bool vb = read_valid_slot(SLOT_B_ADDR, &hb, &dummy);

    /* 选择空闲或更旧的槽位，绝不破坏当前唯一有效副本 */
    uint32_t target_addr = SLOT_A_ADDR;
    uint32_t next_seq = 1U;
    if (va && !vb) {
        target_addr = SLOT_B_ADDR;
        next_seq = ha.seq + 1U;
    } else if (!va && vb) {
        target_addr = SLOT_A_ADDR;
        next_seq = hb.seq + 1U;
    } else if (va && vb) {
        if ((int32_t)(hb.seq - ha.seq) > 0) {
            target_addr = SLOT_A_ADDR;
            next_seq = hb.seq + 1U;
        } else {
            target_addr = SLOT_B_ADDR;
            next_seq = ha.seq + 1U;
        }
    }

    if (!sim_flash_erase_sector(target_addr)) {
        return false;
    }

    /* 关键顺序 1：先写 Payload 正文！ */
    uint32_t payload_addr = target_addr + (uint32_t)sizeof(slot_header_t);
    if (!sim_flash_write(payload_addr, cfg, (uint32_t)sizeof(*cfg))) {
        return false;
    }

    /* 回读校验正文无误后，才构造带魔数与 CRC32 的 Header */
    device_cfg_t verify;
    sim_flash_read(payload_addr, &verify, (uint32_t)sizeof(verify));
    if (memcmp(&verify, cfg, sizeof(*cfg)) != 0) {
        return false;
    }

    slot_header_t hdr;
    hdr.magic = CFG_MAGIC;
    hdr.seq = next_seq;
    hdr.payload_len = (uint32_t)sizeof(*cfg);
    hdr.payload_crc32 = crc32_ieee(cfg, sizeof(*cfg));

    /* 关键顺序 2：最后写入魔数 Header，作为原子提交点！ */
    return sim_flash_write(target_addr, &hdr, (uint32_t)sizeof(hdr));
}

int main(void)
{
    printf("=== Lab 04: Power-Fail-Safe A/B Flash Storage ===\n");

    /* 先验证标准 CRC-32 测试向量 "123456789" -> 0xCBF43926 */
    check(crc32_ieee("123456789", 9U) == 0xCBF43926UL, "CRC-32 标准向量校验通过");

    sim_flash_init();
    device_cfg_t loaded;
    uint32_t seq = 0U;
    check(!cfg_load(&loaded, &seq), "全新空 Flash 返回无有效配置");

    /* 第 1 次保存（写入 Slot A，seq=1） */
    device_cfg_t v1 = {"192.0.2.10", 8080U, 500U, "DEMO_LAB_AP"};
    check(cfg_save(&v1), "首次保存 v1 配置到 Slot A");
    check(cfg_load(&loaded, &seq) && seq == 1U && strcmp(loaded.server_ip, "192.0.2.10") == 0,
          "重启加载 v1 配置成功 (seq=1)");

    /* 第 2 次保存（写入 Slot B）—— 故意在写到第 10 字节时模拟突然断电！ */
    device_cfg_t v2_broken = {"198.51.100.99", 9999U, 100U, "CORRUPT_AP"};
    s_power_cut_after_writes = 10;
    check(!cfg_save(&v2_broken), "模拟写入 Slot B 中途第 10 字节断电 -> 写入失败");
    s_power_cut_after_writes = -1;

    /* 断电重启后再读取：必须自动忽略残缺的 Slot B，无损恢复 Slot A 的 v1！ */
    memset(&loaded, 0, sizeof(loaded));
    check(cfg_load(&loaded, &seq) && seq == 1U &&
          strcmp(loaded.server_ip, "192.0.2.10") == 0 && loaded.server_port == 8080U,
          "断电重启后自动丢弃残缺槽位，100% 恢复 v1 配置不丢不砖");

    /* 第 3 次正常保存（写入 Slot B，seq=2），重启后应自动选用更新的 seq=2 */
    device_cfg_t v3 = {"203.0.113.42", 8443U, 200U, "LAB_WIFI_NEW"};
    check(cfg_save(&v3), "恢复供电后正常保存 v3 到 Slot B");
    check(cfg_load(&loaded, &seq) && seq == 2U &&
          strcmp(loaded.server_ip, "203.0.113.42") == 0 && loaded.server_port == 8443U,
          "重启自动选中更高版本号 v3 (seq=2)");

    printf("\nResult: %s (%d failure(s))\n", s_failures == 0 ? "ALL PASS" : "FAILED", s_failures);
    return s_failures == 0 ? 0 : 1;
}
