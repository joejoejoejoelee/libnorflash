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
    chip.op3.num_erase = 3;
    chip.op3.erase[0] = {0x20, 12};
    chip.op3.erase[1] = {0x52, 15};
    chip.op3.erase[2] = {0xD8, 16};
    chip.fail_reg.read_op = 0xFF;  // 声明"没有失败标志寄存器"

    MockSpiBackend mock;
    mock.rx_data = {0x00, 0x00};
    NorFlash flash(mock);

    CHECK(flash.erase(chip, 0x2000, 8*1024) == NOR_OK);
    CHECK(mock.tx_history.size() == 6);
    CHECK(mock.tx_history[1][0] == 0x20);
    CHECK(mock.tx_history[1][1] == 0x00 && mock.tx_history[1][2] == 0x20 && mock.tx_history[1][3] == 0x00);

    std::cout << "test_erase: PASS" << std::endl;
    return 0;
}
