#pragma once
#include <vector>
#include "norflash/spi_backend.h"

namespace norflash {

    class MockSpiBackend : public SpiBackend {
    public:
        int open(const char* dev) override { return 0; }
        int close() override { return 0; }

        // 关键：把发出去的 tx 记录下来，测试才能断言"你发了正确的命令"
        int transfer(const uint8_t* tx, uint8_t* rx, size_t len) override {
            tx_log.assign(tx, tx + len);
            transfer_count++;
            if (rx) {                                   // ← 新增：把预设响应回填给 rx
                for (size_t i = 0; i < len && i < rx_data.size(); i++) {
                    rx[i] = rx_data[i];
                }
            }
            return 0;
        }

        int set_cs(bool assert) override { cs_state = assert; return 0; }
        int set_speed(uint32_t hz) override { speed = hz; return 0; }
        int set_mode(E_SPI_MODE mode) override { this->mode = mode; return 0; }

        // —— 供测试断言用的记录字段 ——
        std::vector<uint8_t> tx_log;
        std::vector<uint8_t> rx_data;
        int transfer_count = 0;
        bool cs_state = false;
        uint32_t speed = 0;
        E_SPI_MODE mode = E_SPI_MODE::MODE0;
    };

} // namespace norflash
