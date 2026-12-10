#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    uint8_t bfp_mx25[8] = {
        0xE5, 0x20, 0xFB, 0xFF,      // DWORD 0
        0xFF, 0xFF, 0xFF, 0x1F       // DWORD 1: density = 0x1FFFFFFF
    };
    uint8_t bfp_mt25[8] = {
        0xE5, 0x20, 0xFB, 0xFF,      // DWORD 0
        0xFF, 0xFF, 0xFF, 0x3F       // DWORD 1: density = 0x3FFFFFFF
    };
    norflash_chip chip_mx25 = {};
    norflash_chip chip_mt25 = {};

    MockSpiBackend mock;
    NorFlash flash(mock);

    CHECK(flash.sfdp_parse_bfp(chip_mx25, bfp_mx25, 8) == NOR_OK);
    CHECK(chip_mx25.capacity == 64u * 1024u * 1024u);   // 512Mbit = 64MB
    CHECK(chip_mx25.op3.erase[0].cmd == 0x20);          // 4KB 擦除 opcode
    CHECK(chip_mx25.op3.erase[0].size_exp == 12);       // 2^12 = 4KB
    CHECK(chip_mx25.addr_bytes == 4);                   // 64MB > 16MB → 4 字节地址

    CHECK(flash.sfdp_parse_bfp(chip_mt25, bfp_mt25, 8) == NOR_OK);
    CHECK(chip_mt25.capacity == 128u * 1024u * 1024u);   // 1Gbit = 128MB
    CHECK(chip_mt25.op3.erase[0].cmd == 0x20);          // 4KB 擦除 opcode
    CHECK(chip_mt25.op3.erase[0].size_exp == 12);       // 2^12 = 4KB
    CHECK(chip_mt25.addr_bytes == 4);                   // 128MB > 16MB → 4 字节地址

    std::cout << "test_bfp: PASS" << std::endl;
    return 0;
}
