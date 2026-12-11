cmake_minimum_required(VERSION 3.16)
project(embedded_starter_labs C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

enable_testing()

function(add_lab_target target_name)
    add_executable(${target_name} ${ARGN})
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Werror -Wpedantic)
    endif()
    add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

add_lab_target(lab01_bits_and_fsm
    lab01_bits_and_fsm/main.c
)

add_lab_target(lab02_ringbuf_uart_frame
    lab02_ringbuf_uart_frame/main.c
)

add_lab_target(lab03_port_vtable_host_sim
    lab03_port_vtable_host_sim/demo_app.c
    lab03_port_vtable_host_sim/main_host.c
)
target_include_directories(lab03_port_vtable_host_sim PRIVATE
    lab03_port_vtable_host_sim
)

add_lab_target(lab04_power_safe_storage
    lab04_power_safe_storage/main.c
)
