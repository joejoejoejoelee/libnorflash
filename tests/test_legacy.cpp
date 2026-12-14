#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    norflash_chip chip = {};

    MockSpiBackend mock;
    mock.responses[0x5A] = {};
    mock.responses[0x9F] = {0x00, 0xC2, 0x20, 0x1A};
    NorFlash flash(mock);

    CHECK(flash.identify(chip) == NOR_OK);
    CHECK(chip.jedec_id == 0xC2201A);                    // ① 读到了 ID
    CHECK(chip.capacity == 64u * 1024u * 1024u);         // ④ 解析出 64MB
    CHECK(chip.addr_bytes == 4);                          // 容量 >16MB → 4 字节
    CHECK(chip.op3.erase[0].cmd == 0x20);                 // 4KB 擦除
    std::cout << "test_legacy: PASS" << std::endl;
    return 0;
}
