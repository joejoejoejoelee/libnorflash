#pragma once
#include "norflash/spi_backend.h"

namespace norflash {

class SpidevBackend : public SpiBackend
{
public:
    SpidevBackend();
    ~SpidevBackend();

    int open(const char* dev) override;
    int close() override;
    int transfer(const uint8_t* tx, uint8_t* rx, size_t len) override;
    int set_cs(bool assert) override;
    int set_speed(uint32_t hz) override;
    int set_mode(E_SPI_MODE mode) override;

private:
    int fd_;
    uint32_t speed_;
    E_SPI_MODE mode_;
};

} // namespace norflash
