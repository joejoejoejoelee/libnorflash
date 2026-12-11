#include <iostream>
#include <iomanip>
#include "norflash/norflash.h"
#include "spidev/spidev_backend.h"

int main(int argc, char* argv[]) {
    using namespace norflash;
    if (argc < 2) {
        std::cerr << "usage: norflash_cli <spidev>" << std::endl;
        return 1;
    }

    SpidevBackend backend;
    if (backend.open(argv[1]) != 0) {
        std::cerr << "open " << argv[1] << " failed" << std::endl;
        return 1;
    }

    NorFlash flash(backend);
    norflash_chip chip = {};
    chip.op3.rdid = 0x9F;
    chip.op3.rdsfdp = 0x5A;

    int ret = flash.identify(chip);
    if (ret != NOR_OK) {
        std::cerr << "identify failed: " << ret << std::endl;
        std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
        return 1;
    }

    std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
    std::cout << "capacity: " << chip.capacity / 1024 / 1024 << " MB" << std::endl;
    std::cout << "addr_bytes: " << (int)chip.addr_bytes << std::endl;

    // 读前 256 字节，hex dump
    uint8_t buf[256] = {0};
    ret = flash.read(chip, 0, buf, sizeof(buf));
    if (ret != NOR_OK) {
        std::cerr << "read failed: " << ret << std::endl;
        return 1;
    }
    std::cout << "first 256 bytes:" << std::endl;
    for (int i = 0; i < 256; i++) {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)buf[i] << " ";
        if ((i + 1) % 16 == 0) std::cout << std::endl;
    }

    backend.close();
    return 0;
}