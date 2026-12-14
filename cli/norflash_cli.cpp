#include <iostream>
#include <iomanip>
#include "norflash/norflash.h"
#include "spidev/spidev_backend.h"
using namespace norflash;
// 初始化
void init_mx25(norflash_chip& chip);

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
    init_mx25(chip);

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

void init_mx25(norflash_chip &chip) {
    chip.page_size = 256;                 // ← 修 gap ①

    // 3 字节命令集（JEDEC 标准）
    chip.op3.read = 0x03;  chip.op3.fast_read = 0x0B;
    chip.op3.page_prog = 0x02;  chip.op3.wren = 0x06;
    chip.op3.rdid = 0x9F;  chip.op3.rdsfdp = 0x5A;
    chip.op3.erase[0] = {0x20, 12};       // 4KB
    chip.op3.erase[1] = {0x52, 15};       // 32KB
    chip.op3.erase[2] = {0xD8, 16};       // 64KB
    chip.op3.num_erase = 3;

    // 4 字节命令集（MT25 专用 opcode）
    chip.op4.read = 0x13;  chip.op4.fast_read = 0x0C;
    chip.op4.page_prog = 0x12;  chip.op4.wren = 0x06;   // 无地址命令，两套一样
    chip.op4.rdid = 0x9F;  chip.op4.rdsfdp = 0x5A;
    chip.op4.erase[0] = {0x21, 12};       // 4 字节 4KB
    chip.op4.erase[1] = {0x5C, 15};       // 4 字节 32KB
    chip.op4.erase[2] = {0xDC, 16};       // 4 字节 64KB
    chip.op4.num_erase = 3;

    // 状态寄存器：WIP 在 SR1(05h) 的 bit0
    chip.regs[0].read_op = 0x05;
    chip.regs[0].write_op = 0x01;
    chip.regs[0].wip_bit = 0;
    chip.num_regs = 1;
    chip.fail_reg.read_op = 0xFF;         // 第一版先不查失败标志
}
