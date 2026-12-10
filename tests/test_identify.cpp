#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    MockSpiBackend mock;
    // 构造完整假 SFDP 空间（24 字节）
    mock.sfdp_space = {
        'S','F','D','P', 0x00,0x01, 0x00, 0xFF,          // 头：NPH=0
        0x00,0xFF, 0x00,0x01, 0x10,0x00,0x00, 0xFF,      // 参数头：BFP，指针=0x10
        0xE5,0x20,0xFB,0xFF, 0xFF,0xFF,0xFF,0x1F         // BFP 表：64MB
    };
    mock.responses[0x9F] = {0x00, 0xC2, 0x20, 0x1A};     // 9Fh → ID

    norflash_chip chip = {};
    chip.op3.rdid = 0x9F;
    chip.op3.rdsfdp = 0x5A;
    NorFlash flash(mock);

    CHECK(flash.identify(chip) == NOR_OK);
    CHECK(chip.jedec_id == 0xC2201A);                    // ① 读到了 ID
    CHECK(chip.capacity == 64u * 1024u * 1024u);         // ④ 解析出 64MB
    CHECK(chip.addr_bytes == 4);                          // 容量 >16MB → 4 字节
    CHECK(chip.op3.erase[0].cmd == 0x20);                 // 4KB 擦除
    std::cout << "test_identify: PASS" << std::endl;
    return 0;
}
