#include <iostream>                                                                            
#include "norflash/norflash_chip.h"                                                              
              
#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {                                                                                   
    using namespace norflash;

    opcode_set op = {0x03, 0x0B, 0x02, 0x06, 0x9F, 0x5A, {{0x20, 12}, {0x52, 15}, {0xD8, 16}, {0, 0}}, 128};
    nor_reg reg = {{0}, {0}, {0}, {0}};

    norflash_chip mt25 = {};
    mt25.name = "MT25QL01GBBB";
    mt25.capacity = 128*1024*1024;
    mt25.page_size = 256;

    // 3 字节地址命令集（擦除用 20h/52h/D8h）
    opcode_set op3 = {0x03, 0x0B, 0x02, 0x06, 0x9F, 0x5A,
                        {{0x20,12},{0x52,15},{0xD8,16},{0,0}}, 3};
    // 4 字节地址命令集（擦除用 21h/5Ch/DCh！）
    opcode_set op4 = {0x13, 0x0C, 0x12, 0x06, 0x9F, 0x5A,
                        {{0x21,12},{0x5C,15},{0xDC,16},{0,0}}, 3};

    mt25.op3 = op3;
    mt25.op4 = op4;

    mt25.addr_bytes = 4;
    mt25.read_dummy = 8;
    mt25.enter_quad_cmd = 0x35;
    mt25.num_regs = 0;
    
    CHECK(mt25.capacity == 128 * 1024 * 1024);
    CHECK(mt25.op4.erase[0].cmd == 0x21);    // 4 字节 4KB 擦除
    CHECK(mt25.op4.erase[2].cmd == 0xDC);    // 4 字节 64KB 擦除
    CHECK(mt25.op3.erase[0].cmd == 0x20);    // 3 字节 4KB 擦除
    CHECK(mt25.op3.num_erase == 3);          // 3 种擦除粒度

    std::cout << "test_chip: PASS" << std::endl;
    return 0;                     
}