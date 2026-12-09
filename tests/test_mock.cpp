#include <iostream>
#include "norflash/spi_backend.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;
    MockSpiBackend mock;

    uint8_t tx[3] = {0x9F};   // 模拟发 RDID
    uint8_t rx[3] = {0};

    CHECK(mock.transfer(tx, rx, 3) == 0);
    CHECK(mock.transfer_count == 1);       // 调了一次
    CHECK(mock.tx_log.size() == 3);        // 记录了 3 字节
    CHECK(mock.tx_log[0] == 0x9F);         // 第一字节是 9Fh

    std::cout << "test_mock: PASS" << std::endl;
    return 0;
}