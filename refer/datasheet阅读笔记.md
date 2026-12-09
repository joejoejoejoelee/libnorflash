# NOR Flash Datasheet 阅读笔记（libnorflash）

> 本笔记汇总本项目从立项到现在的**所有 datasheet 相关讨论**，作为以后每换一颗新芯片时的阅读模板。
> 参考手册位置：本目录下的 `MX25l51245G.pdf`（旧料）与 `MT25QL01GBBB` 规格书（新料）。

---

## 1. 必须刻进脑子里的核心概念

### 1.1 容量单位：永远是 bit，不是 byte

- NOR flash 的容量**按 bit 标**：`MX25L51245G` 的 "512" 是 **512Mbit = 64MB**；`MT25QL01GBBB` 的 "01G" 是 **1Gbit = 128MB**。
- **÷8 才是 MB**。把 bit 当 byte 会差 8 倍——本项目真实踩过这个坑（把 512Mbit 写成了 512MB）。
- 常见容量对照：`064=8MB`、`128=16MB`、`256=32MB`、`512=64MB`、`01G=128MB`。

### 1.2 dummy cycles（空转时钟）

- **一句话**：发完命令+地址后，芯片需要时间准备数据，这期间主机"继续敲时钟但不读数据"，这几个空时钟就是 dummy cycles。
- **本质**：拿几个空时钟，换更高的读速度。
- 对比：

| 命令 | opcode | dummy | 速度 |
|------|--------|-------|------|
| READ | 03h | 无 | 慢 |
| FAST READ | 0Bh | 有（可配置） | 快 |

- **单位坑**：datasheet 有时写 "clock cycles"（时钟），有时写 "byte"（字节），**8 clocks = 1 byte**，别混。
- **可能是可配置的**：MT25 的 Nonvolatile Configuration Register `bits 15:12` 就是 "Number of dummy clock cycles"（1~14，`1111=Default`）。dummy 越多 → 能跑的时钟越高（见 "Supported Clock Frequencies" 表）。
- **反例**：`5Ah`（RDSFDP）的 dummy 是**写死的 8 个时钟**，不受配置影响。

### 1.3 x-y-z 协议记号（命令线数-地址线数-数据线数）

datasheet 命令总表的脚注原文：

> *"The protocol columns show the number of DQn lines a command uses to transmit command, address, and data information, as shown in these examples: command-address-data = 1-1-1, or 1-2-2, or 2-4-4."*

即 **x-y-z = 命令线数-地址线数-数据线数**：

| 命令 | 记号 | 含义 |
|------|------|------|
| 03h READ | 1-1-1 | 全单线 |
| 0Bh FAST READ | 1-1-1 | 全单线，只是多了 dummy（**它不是 dual/quad**） |
| 3Bh FAST READ DUAL OUTPUT | 1-1-2 | 仅数据双线 |
| BBh DUAL I/O FAST READ | 1-2-2 | 地址+数据双线 |
| 6Bh QUAD OUTPUT FAST READ | 1-1-4 | 仅数据四线 |
| EBh QUAD I/O FAST READ | 1-4-4 | 地址+数据四线 |

> **常见误区**：把命令总表里的 Extended/Dual/Quad **三列**当成"某命令有三个变体"。错——那三列是描述"同一条命令在三种协议下各用几根线"。

### 1.4 引脚复用 SIO0~SIO3

- 标准 SPI：`SI`（只进）、`SO`（只出）、`SCK`、`CS#`，一周期传 1 bit。
- quad 四线模式把空闲引脚借来当数据线：

| 原引脚 | quad 模式下变成 |
|--------|---------------|
| SI | SIO0 |
| SO | SIO1 |
| WP# | SIO2 |
| RESET#/HOLD# | SIO3 |

- **SIO = Serial In/Out（双向）**；SI/SO 是单向。改名 = 单向变双向。
- **推论**：进 quad 后，WP# 和 RESET# 的写保护/复位功能**暂时失效**（引脚被数据占用）。

### 1.5 QE 位（Quad Enable）

- QE = "批准把 WP#/RESET# 改成数据线"的开关。
- **各厂位置不同，SFDP 不给**（这是本项目的头号技术难点）：

| 厂商 | quad 使能方式 |
|------|--------------|
| Macronix MX25L/MX25U | 状态寄存器 SR1 的 **bit6**（0x40），读写 SR 用 05h/01h |
| Micron MT25Q | 配置寄存器 CR 的 "Quad I/O protocol" 位，或专用命令 `ENTER QUAD INPUT/OUTPUT MODE (35h)`；CR 读写用 B5h/B1h、85h/81h、65h/61h |

### 1.6 3 字节 vs 4 字节命令是两套

- 3 字节地址上限 = 16MB；容量 >16MB 的芯片（64MB/128MB）**必须 4 字节寻址**。
- 很多芯片提供**两套独立 opcode**（不是切换模式）：

| 操作 | 3 字节命令 | 4 字节命令 |
|------|-----------|-----------|
| 读 | 03h | 13h |
| 页编程 | 02h | 12h |
| 4KB 擦除 | 20h | 21h |
| 32KB 擦除 | 52h | 5Ch |
| 64KB 擦除 | D8h | DCh |

- **教训**：`12h/13h/21h/5Ch/DCh` 是**行业通用的 4 字节命令**，不是某家私有命令。

---

## 2. 两款芯片查证记录

### 2.1 MX25L51245G（旧料，Macronix）

- 容量：**512Mbit = 64MB**（SFDP 密度字段 `1FFF FFFFh` 解码确认）。
- SFDP：支持，**JESD216B**；命令 `5Ah`；序列 = `5Ah + 3字节地址 + 1 dummy 字节`；**RDSFDP 不支持 4 字节地址**。
- SFDP BFP 关键字段：4KB 擦除指令 `20h`；地址字节数 = 3 或 4；支持 (1-1-4) `6Bh`、(1-4-4) `EBh`（wait states 4 / mode bits 2）、(1-1-2)/(1-2-2)。
- QE 位：SR1 **bit6**（0x40）。

### 2.2 MT25QL01GBBB（新料，Micron）

- 容量：**1Gbit = 128MB**，3V，quad。
- SFDP：支持，**JESD216 rev 1.6 = JESD216B**；`5Ah` 序列 = 命令 + **3 字节地址 + 固定 8 个 dummy 时钟**（地址永远是 3 字节）。
- 擦除粒度：**4KB / 32KB / 64KB** 三种（+ die erase `C4h`）。
- 3 字节/4 字节两套擦除 opcode：`20h/52h/D8h` ↔ `21h/5Ch/DCh`。
- quad 使能：配置寄存器（NVCR bits 15:12 还兼管 dummy 数）+ `35h` 命令。
- 关键时序（AC Characteristics，注意单位是 s 还是 ms）：

| 参数 | 含义 | 典型 | 最大 |
|------|------|------|------|
| tPP | 页编程 256B | 120us | **1800us** |
| tSSE | 4KB 子扇区擦除 | 0.05s | 0.4s |
| tSSE | 32KB 子扇区擦除 | 0.1s | 1s |
| tSE | 64KB 扇区擦除 | 0.15s | **1s** |
| tBE | 512Mb die 擦除 | 153s | **460s** |

- **结论**：整片擦除最坏要十几分钟 → 本项目 F4 "只擦写入区域" 的铁证；N1 "<5min" 只是典型值，最坏 ~19min。

### 2.3 两芯片对比

| 项 | MX25L51245G | MT25QL01GBBB |
|----|-------------|--------------|
| 容量 | 512Mbit(64MB) | 1Gbit(128MB) |
| 地址宽度 | 4 字节 | 4 字节 |
| SFDP | JESD216B | JESD216B |
| RDSFDP dummy | 1 字节 | 8 时钟（=1 字节） |
| quad 使能 | SR1.bit6 | CR + 35h 命令 |
| 擦除粒度 | 4K/64K（SFDP 给） | 4K/32K/64K + die |

---

## 3. datasheet 结构地图（4 类章节）

一颗 SPI NOR 芯片的命令信息分散在 **4 类章节**，读任何命令都要"跳着看"：

| 章节类别 | 里面有什么 | 查什么时去这里 |
|---------|-----------|---------------|
| **Command Definitions（命令总表）** | 所有 opcode + 协议记号(1-1-4 等) + 总表脚注 | 查 opcode、协议记号、通用规则 |
| **…Operations / Timings（分命令时序）** | 每条命令的时序波形图 + 专属脚注 | 查"这条命令发几字节地址、几个 dummy" |
| **Register 章（寄存器）** | SR / FlagSR / CR 每一位定义 | 查 WIP 位、QE 位、dummy 配置位 |
| **Electrical Specifications（电气特性）** | AC 参数 tPP/tSE/tBE、时钟上限 | 查"要等多久、时钟能跑多快" |

### MT25QL01GBBB 具体页码（对照目录）

| 章节 | 页码 |
|------|------|
| Status Register | 19 |
| Flag Status Register | 21 |
| Internal Configuration Register | 23 |
| **Nonvolatile Configuration Register**（dummy bits 15:12 在这） | 24 |
| Volatile Configuration Register | 26 |
| **Supported Clock Frequencies**（dummy↔频率表） | 27 |
| Enhanced Volatile Configuration Register | 30 |
| Serial Flash Discovery Parameter Data（SFDP） | 35 |
| **Command Definitions**（Table 21 总表 + 协议脚注） | 36 |
| READ ID Operations | 43 |
| READ SERIAL FLASH DISCOVERY PARAMETER（5Ah） | 44 |
| READ MEMORY Operations | 45 |
| 4-BYTE READ MEMORY Operations | 46 |
| READ MEMORY Operations Timings | 47 |
| WRITE ENABLE/DISABLE Operations | 54 |
| READ REGISTER Operations | 55 |
| WRITE REGISTER Operations | 57 |
| PROGRAM Operations | 60 |
| ERASE Operations | 64 |

---

## 4. 读一条命令的四步法

以 FAST READ 为例：

1. **命令总表**（MT25 第 36 页）→ 找到 `FAST READ 0Bh`，看协议记号 = 1-1-1；
2. **时序图**（第 47 页）→ 看发完地址后跟几个 dummy；
3. **寄存器章**（第 24 页）→ 看 dummy 数能否被 NVCR bits 15:12 改；
4. **电气特性** → 看这样配置能跑多少 MHz。

四步跳完，这条命令才算真懂。

---

## 5. 踩过的坑（自检清单）

1. ❌ **bit 当 byte**：512Mbit 写成 512MB（差 8 倍）。
2. ❌ **单位看错**：tSE 读成 0.8ms（其实那是 tPOTP 的值，且是 ms 不是 s；tSE 是 0.15~1s）。
3. ❌ **AC 表看串行**：参数名/数值/单位四列没对齐就抄。
4. ❌ **把命令表三列当"命令变体"**：Extended/Dual/Quad 是协议列，不是 0Bh 的三个版本。
5. ❌ **在错误章节找信息**：去 Operations Timings 找寄存器位定义（寄存器在 Register 章）。
6. ❌ **把 4 字节命令当某家私有**：12h/13h/21h/5Ch/DCh 是行业通用。
7. ⚠️ **dummy 单位混淆**：clock cycles vs byte，8:1。
8. ⚠️ **AC 表先看单位再看数字**：ms 和 s 差 1000 倍。
9. ⚠️ **"Don't Care"** = 这些位爱是什么是什么，芯片不关心（常见于无地址/无 dummy 命令的时序图）。

---

## 6. 关键命令速查表

| 命令 | opcode | 地址 | dummy | 数据方向 |
|------|--------|------|-------|---------|
| READ | 03h | 3B（4B 用 13h） | 无 | 出 |
| FAST READ | 0Bh | 3B/4B | 可配置（典型 8） | 出 |
| QUAD OUTPUT FAST READ | 6Bh | 3B/4B | 可配置 | 出（4 线） |
| QUAD I/O FAST READ | EBh | 3B/4B | 可配置 | 出（4 线） |
| PAGE PROGRAM | 02h | 3B（4B 用 12h） | 无 | 入 |
| 4KB SUBSECTOR ERASE | 20h | 3B（4B 用 21h） | 无 | — |
| 32KB SUBSECTOR ERASE | 52h | 3B（4B 用 5Ch） | 无 | — |
| SECTOR ERASE 64KB | D8h | 3B（4B 用 DCh） | 无 | — |
| BULK/DIE ERASE | C7h/C4h | 无 | 无 | — |
| WRITE ENABLE | 06h | 无 | 无 | — |
| WRITE DISABLE | 04h | 无 | 无 | — |
| READ STATUS REGISTER | 05h | 无 | 无 | 出 |
| WRITE STATUS REGISTER | 01h | 无 | 无 | 入 |
| READ JEDEC ID | 9Fh | 无 | 无 | 出 |
| READ SFDP | 5Ah | 3B（永远 3B） | 8 时钟（固定） | 出 |
| ENTER QUAD I/O MODE | 35h | 无 | 无 | —（Micron 专用） |
