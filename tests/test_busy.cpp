#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    norflash_chip chip = {};
    chip.name = "fake";
    chip.regs[0].read_op = 0x05;
    chip.regs[0].wip_bit = 0;
    chip.fail_reg.read_op = 0xFF;

    MockSpiBackend mock;
    NorFlash flash(mock);

     // 用例1：芯片一直忙 → 超时
    mock.rx_data = {0x00, 0x01};    // status=0x01 → WIP=1（一直忙）
    CHECK(flash.wait_busy(chip, 50) == NOR_ERR_TIMEDOUT);

    // 用例2：芯片空闲 → 立即返回 OK
    mock.rx_data = {0x00, 0x00};    // status=0x00 → WIP=0（空闲）
    CHECK(flash.wait_busy(chip, 50) == NOR_OK);

    std::cout << "test_busy: PASS" << std::endl;
    return 0;
}
