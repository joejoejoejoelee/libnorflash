#include "spidev_backend.h"
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

namespace norflash {

SpidevBackend::SpidevBackend()
    : fd_(-1)
    , speed_(1000000)
    , mode_(E_SPI_MODE::MODE0)
{
}

SpidevBackend::~SpidevBackend()
{
}

int SpidevBackend::open(const char* dev) {
    fd_ = ::open(dev, O_RDWR);
    if (fd_ < 0) return -1;

    uint8_t m = SPI_MODE_0;
    switch (mode_)
    {
        case E_SPI_MODE::MODE1: m = SPI_MODE_1; break;
        case E_SPI_MODE::MODE2: m = SPI_MODE_2; break;
        case E_SPI_MODE::MODE3: m = SPI_MODE_3; break;
        default: m = SPI_MODE_0; break;
    }

    if (ioctl(fd_, SPI_IOC_WR_MODE, &m) < 0) return -1;
    if (ioctl(fd_, SPI_IOC_WR_MAX_SPEED_HZ, &speed_) < 0) return -1;
    return 0;
}

int SpidevBackend::close() {
    if (fd_ >= 0) {::close(fd_); fd_ = -1;}
    return 0;
}

int SpidevBackend::transfer(const uint8_t* tx, uint8_t* rx, size_t len) {
    struct spi_ioc_transfer msg = {};
    msg.tx_buf = (uintptr_t)tx;
    msg.rx_buf = (uintptr_t)rx;   // rx 为 nullptr 时 = 只发不收
    msg.len = len;
    msg.speed_hz = 0;               // 用 open 时设的默认速度
    msg.bits_per_word = 0;          // 用默认 8 位
    msg.cs_change = 0;              // 单条消息，CS 在消息结束自动拉高

    if (ioctl(fd_, SPI_IOC_MESSAGE(1), &msg) < 0) return -1;
    return 0;
}

int SpidevBackend::set_cs(bool assert) {
    (void)assert;                       // spidev 的 CS 由 cs_change 管理
    return 0;
}

int SpidevBackend::set_speed(uint32_t hz) {
    speed_ = hz;
    if (fd_ >= 0) return ioctl(fd_, SPI_IOC_WR_MAX_SPEED_HZ, &speed_);
    return 0;
}

int SpidevBackend::set_mode(E_SPI_MODE mode) {
    mode_ = mode;
    if (fd_ >= 0) {
        uint8_t m = SPI_MODE_0;
        switch (mode_)
        {
            case E_SPI_MODE::MODE1: m = SPI_MODE_1; break;
            case E_SPI_MODE::MODE2: m = SPI_MODE_2; break;
            case E_SPI_MODE::MODE3: m = SPI_MODE_3; break;
            default: break;
        }
        if (ioctl(fd_, SPI_IOC_WR_MODE, &m) < 0) return -1;
    }
    return 0;
}

} // namespace norflash
