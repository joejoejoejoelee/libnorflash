#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    norflash_chip chip = {};
    chip.capacity = 1024 * 1024;
    chip.page_size = 256;
    chip.addr_bytes = 3;
    chip.op3.read = 0x03;
    chip.op3.page_prog = 0x02;
    chip.op3.wren = 0x06;

    MockSpiBackend mock;
    mock.rx_data = {0x00, 0x00, 0x00, 0x00, 0xDE, 0xAD, 0xBE, 0xEF};
    NorFlash flash(mock);

    uint8_t buf[4] = {0};
    CHECK(flash.read(chip, 0, buf, 4) == NOR_OK);
    CHECK(buf[0] == 0xDE && buf[1] == 0xAD && buf[2] == 0xBE && buf[3] == 0xEF);

    std::cout << "test_read: PASS" << std::endl;
    return 0;
}
