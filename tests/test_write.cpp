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
    chip.op3.page_prog = 0x02;
    chip.op3.wren = 0x06;
    chip.regs[0].read_op = 0x05;
    chip.regs[0].wip_bit = 0;
    chip.fail_reg.read_op = 0xFF;  // 声明"没有失败标志寄存器"

    MockSpiBackend mock;
    mock.rx_data = {0x00, 0x00};    // wait_busy 立即空闲
    NorFlash flash(mock);

    uint8_t data[300] = {0};        // 300 字节
    // 从地址 100 写 300 字节 → 第一页剩 156，第二页 144
    CHECK(flash.write(chip, 100, data, 300) == NOR_OK);

   CHECK(mock.tx_history[0].size() == 1 && mock.tx_history[0][0] == 0x06);   // [0] WREN
   CHECK(mock.tx_history[1].size() == 1 + 3 + 156);                           // [1] 第一页
   CHECK(mock.tx_history[1][0] == 0x02);                                      // page_prog
   CHECK(mock.tx_history[1][1] == 0x00 && mock.tx_history[1][2] == 0x00 && mock.tx_history[1][3] == 100);
   CHECK(mock.tx_history[2].size() == 2 && mock.tx_history[2][0] == 0x05);    // [2] wait_busy 读 SR

   CHECK(mock.tx_history[3].size() == 1 && mock.tx_history[3][0] == 0x06);    // [3] 第二次 WREN
   CHECK(mock.tx_history[4].size() == 1 + 3 + 144);                           // [4] 第二页
   CHECK(mock.tx_history[4][0] == 0x02);
   CHECK(mock.tx_history[4][1] == 0x00 && mock.tx_history[4][2] == 0x01 && mock.tx_history[4][3] == 0x00); // 地址=256
   CHECK(mock.tx_history[5].size() == 2 && mock.tx_history[5][0] == 0x05);    // [5] wait_busy 读 SR

    std::cout << "test_write: PASS" << std::endl;
    return 0;
}
