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
            
            // 先找命令专属响应，找不到再退回默认 rx_data                                                                        
            auto it = responses.find(tx[0]);                                                                                     
            const std::vector<uint8_t>& resp = (it != responses.end()) ? it->second : rx_data;                                   
                                                                                                                                    
            if (rx) {                                                                                                            
                for (size_t i = 0; i < len && i < resp.size(); i++) rx[i] = resp[i];                                             
            }
            return 0;
        }

        int set_cs(bool assert) override { cs_state = assert; return 0; }
        int set_speed(uint32_t hz) override { speed = hz; return 0; }
        int set_mode(E_SPI_MODE mode) override { this->mode = mode; return 0; }

        // —— 供测试断言用的记录字段 ——
        std::map<uint8_t, std::vector<uint8_t>> responses;
        std::vector<std::vector<uint8_t>> tx_history;
        std::vector<uint8_t> rx_data;
        int transfer_count = 0;
        bool cs_state = false;
        uint32_t speed = 0;
        E_SPI_MODE mode = E_SPI_MODE::MODE0;
    };

} // namespace norflash
