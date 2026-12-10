#pragma once

#include <cstdint>

namespace norflash {

    // 状态 / 配置寄存器
    struct nor_reg
    {
        uint8_t read_op;
        uint8_t write_op;
        uint8_t wip_bit;    // WIP(Write In Progress)位
        uint8_t wel_bit;    // WEL(Write Enable Latch)位
        uint8_t qe_bit;     // QE(Quad Enable)位
        uint8_t bp_mask;    // BP(Bit Protect)位
    };

    // 失败标志寄存器
    struct nor_fail_reg
    {
        uint8_t read_op;
       uint8_t erase_fail_bit;   // 擦除失败位
       uint8_t prog_fail_bit;    // 编程失败位
       uint8_t protect_fail_bit; // 保护错误位
    };

    // 擦除cmd + size
    struct erase_entry
    {
        uint8_t cmd;
        uint8_t size_exp;
    };

    // 一套命令集（把"擦除表"收进来，因为 3 字节/4 字节的擦除 opcode 不同）
    struct opcode_set {
        uint8_t read;
        uint8_t fast_read;
        uint8_t page_prog;
        uint8_t wren;
        uint8_t rdid;
        uint8_t rdsfdp;

        erase_entry erase[4];

        uint8_t num_erase;
    };

    struct norflash_chip {
        uint32_t jedec_id;
        const char *name;
        uint32_t capacity;
        uint16_t page_size;

        opcode_set op3;      // 3 字节地址命令集
        opcode_set op4;      // 4 字节地址命令集

        uint8_t addr_bytes;      // 当前地址宽度（运行时状态，4）
        uint8_t read_dummy;      // fast read 的 dummy cycles

        uint8_t enter_quad_cmd;
        uint8_t num_regs;

        nor_reg regs[4];         // 固定上限，避免 VLA

        nor_fail_reg fail_reg;   // 失败标志寄存器
    };
} // namespace norflash
