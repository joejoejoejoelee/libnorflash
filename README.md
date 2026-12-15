# libnorflash
libnorflash是一个用于检测、读取、写入、擦除nor flash芯片的实用库。 它的主要作用是固件烧录，比如FPGA固件。

## 特性
   - SFDP (JESD216) 自动识别：容量/页大小/擦除粒度/地址宽度/4字节命令
   - 无 SFDP 芯片的 legacy 表兜底
   - 硬件无关的 SpiBackend 抽象（Linux spidev / mock）
   - 读/写/擦/校验 + 完整错误处理（超时/失败标志/掉电可发现）
   - 支持根据文件格式（.bit/.bin）解析数据以及dump写 可选编译

## 快速开始

### 构建
```bash
cmake -B build
```

### 单元测试
```bash
cmake --build build --target test
```

### 交叉编译
 ```bash
   cmake -B build-arm \
   -DCMAKE_TOOLCHAIN_FILE=toolchains/xxx-xxx.cmake \
   -DBUILD_TESTS=OFF \ # 根据需要选择要不要构建
   -DENABLE_FILEIO=OFF \ # 根据需要选择要不要构建
   cmake --build build-arm
   // install
   cmake --install build-arm --prefix "$(pwd)/Cinstall"
 ```

## 使用示例
```cpp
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
    backend.set_mode(E_SPI_MODE::MODE0);

    NorFlash flash(backend);
    norflash_chip chip = {};

    int ret = flash.identify(chip);
    if (ret != NOR_OK) {
        std::cerr << "identify failed: " << ret << std::endl;
        return 1;
    }

    std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
    std::cout << "capacity: " << chip.capacity / 1024 / 1024 << " MB" << std::endl;
    std::cout << "addr_bytes: " << (int)chip.addr_bytes << std::endl;
    std::cout << "page_size: " << (int)chip.page_size << std::endl;

    std::cout << "\n=== write/verify/erase self-test ===" << std::endl;
    uint8_t pattern[256];
    for (int i = 0; i < 256; i++) pattern[i] = (i * 7 + 3) & 0xFF;

    ret = flash.erase(chip, 0, 4096);                   //  下面示例会擦写 flash 前 4KB，请勿在存有数据的芯片上运行！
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
```

## 架构
四层架构，分别为：
  1. 应用层: 负责用户使用，加载具体烧录文件，提示烧录进度、支持可选操作指令：读写擦除等。
  2. 核心层: 负责识别/擦/写/校验的流程逻辑，不关心具体 opcode 数值
  3. 数据层: 负责保存并描述每颗芯片的参数（opcode、时序、寄存器布局），只提供数据，不含流程逻辑
  4. 硬件抽象层: 负责管理flash芯片spi通信，模式选择，速度配置等。当前仅支持Linux spidev

## 支持芯片
| 芯片 | 容量 | 识别方式 |
|------|------|------|
| MX25L51245G | 64MB | SFDP / legacy |
| MT25QL01GBBB | 128MB | SFDP / legacy |

## 文档
   - [docs/](docs/) — 完整设计文档
   - [refer/datasheet阅读笔记.md](refer/datasheet阅读笔记.md) — datasheet 阅读笔记

## License
Apache-2.0
