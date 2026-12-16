#pragma once
#include <vector>
#include <map>
#include "norflash/spi_backend.h"

namespace norflash {

    class MockSpiBackend : public SpiBackend {
    public:
        int open(const char* dev) override { return 0; }
        int close() override { return 0; }

        // 关键：把发出去的 tx 记录下来，测试才能断言"你发了正确的命令"
        int transfer(const uint8_t* tx, uint8_t* rx, size_t len) override {
            tx_history.emplace_back(tx, tx + len);
            transfer_count++;

            if (rx) {
                if (tx[0] == 0x5A && len >= 5) {
                    uint32_t addr = (tx[1] << 16) | (tx[2] << 8) | tx[3];  // 解析地址
                    for (size_t i = 0; i < len; i++) rx[i] = 0;
                    for (size_t i = 5; i < len; i++) {                     // 数据从第 5 字节开始
                        size_t off = addr + (i - 5);
                        rx[i] = (off < sfdp_space.size()) ? sfdp_space[off] : 0xFF;
                    }
                } else {
                    auto it = responses.find(tx[0]);
                    const auto& resp = (it != responses.end()) ? it->second : rx_data;
                    for (size_t i = 0; i < len && i < resp.size(); i++) rx[i] = resp[i];
                }
            }
            return 0;
        }

        int set_cs(bool assert) override { cs_state = assert; return 0; }
        int set_speed(uint32_t hz) override { speed = hz; return 0; }
        int set_mode(E_SPI_MODE mode) override { this->mode = mode; return 0; }
        size_t max_transfer_size() const override { return (size_t)-1; }

        // —— 供测试断言用的记录字段 ——
        std::vector<uint8_t> sfdp_space;
        std::map<uint8_t, std::vector<uint8_t>> responses;
        std::vector<std::vector<uint8_t>> tx_history;
        std::vector<uint8_t> rx_data;
        int transfer_count = 0;
        bool cs_state = false;
        uint32_t speed = 0;
        E_SPI_MODE mode = E_SPI_MODE::MODE0;
    };

} // namespace norflash
