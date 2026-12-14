#include <iostream>
#include <iomanip>
#include "norflash/norflash.h"
#include "spidev/spidev_backend.h"
using namespace norflash;

int main(int argc, char* argv[]) {

    if (argc < 2) {
        std::cerr << "usage: norflash_cli <spidev>" << std::endl;
        return 1;
    }

    SpidevBackend backend;
    if (backend.open(argv[1]) != 0) {
        std::cerr << "open " << argv[1] << " failed" << std::endl;
        return 1;
    }
    // backend.set_mode(E_SPI_MODE::MODE0);

    NorFlash flash(backend);
    norflash_chip chip = {};

    int ret = flash.identify(chip);
    if (ret != NOR_OK) {
        std::cerr << "identify failed: " << ret << std::endl;
        std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
        return 1;
    }

    std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
    std::cout << "capacity: " << chip.capacity / 1024 / 1024 << " MB" << std::endl;
    std::cout << "addr_bytes: " << (int)chip.addr_bytes << std::endl;
    std::cout << "page_size: " << (int)chip.page_size << std::endl;

    std::cout << "\n=== write/verify/erase self-test ===" << std::endl;
    uint8_t pattern[256];
    for (int i = 0; i < 256; i++) pattern[i] = (i * 7 + 3) & 0xFF;

    ret = flash.erase(chip, 0, 4096);                   // 擦 4KB
    std::cout << "erase: " << (ret == 0 ? "OK" : "FAIL(" + std::to_string(ret) + ")") << std::endl;

    ret = flash.write(chip, 0, pattern, 256);          // ① 写
    std::cout << "write: " << (ret == 0 ? "OK" : "FAIL(" + std::to_string(ret) + ")") << std::endl;

    uint8_t rb[256] = {0};
    flash.read(chip, 0, rb, 256);                       // ② 读回
    bool match = true;
    for (int i = 0; i < 256; i++) if (rb[i] != pattern[i]) { match = false; break; }
    std::cout << "verify: " << (match ? "OK" : "FAIL") << std::endl;

    ret = flash.erase(chip, 0, 4096);                   // ③ 擦 4KB
    std::cout << "erase: " << (ret == 0 ? "OK" : "FAIL(" + std::to_string(ret) + ")") << std::endl;

    flash.read(chip, 0, rb, 256);                       // ④ 确认 FF
    bool allff = true;
    for (int i = 0; i < 256; i++) if (rb[i] != 0xFF) { allff = false; break; }
    std::cout << "erase-verify: " << (allff ? "OK (all FF)" : "FAIL") << std::endl;

    backend.close();
    return 0;
}
