#include "norflash/norflash.h"
#include <chrono>
#include <thread>
#include <vector>
#include <iostream>

namespace norflash {

static const uint32_t kDefaultTimeoutMs = 1000;
static const uint32_t kEraseTimeoutMs = 2000;

/// @brief JEDEC 通用值
/// @param chip
static void apply_jedec_default(norflash_chip& chip) {
    chip.page_size = 256;                       // 默认

    chip.op3.read = 0x03;  chip.op3.fast_read = 0x0B;
    chip.op3.page_prog = 0x02;  chip.op3.wren = 0x06;
    chip.op3.rdid = 0x9F;  chip.op3.rdsfdp = 0x5A;
    chip.op3.erase[0] = {0x20, 12};  chip.op3.erase[1] = {0x52, 15};  chip.op3.erase[2] = {0xD8, 16};
    chip.op3.num_erase = 3;

    chip.op4.read = 0x13;  chip.op4.fast_read = 0x0C;
    chip.op4.page_prog = 0x12;  chip.op4.wren = 0x06;
    chip.op4.rdid = 0x9F;  chip.op4.rdsfdp = 0x5A;
    chip.op4.erase[0] = {0x21, 12};  chip.op4.erase[1] = {0x5C, 15};  chip.op4.erase[2] = {0xDC, 16};
    chip.op4.num_erase = 3;

    chip.regs[0].read_op = 0x05;    // RDSR
    chip.regs[0].write_op = 0x01;   // WRSR
    chip.regs[0].wip_bit = 0;       // WIP = bit0
    chip.num_regs = 1;
    chip.fail_reg.read_op = 0xFF;   // 默认无失败标志寄存器
}

/// @brief legacy 表
/// @param chip
/// @param jedec_id
/// @return
static int apply_legacy_chip(norflash_chip& chip, uint32_t jedec_id) {
    switch (jedec_id) {
        case 0xC2201A:                          // MX25L51245G
            chip.name = "MX25L51245G";
            chip.capacity = 64u * 1024u * 1024u;
            chip.addr_bytes = 4;
            return NOR_OK;
        case 0x20BA21:                          // MT25QL01GBBB
            chip.name = "MT25QL01GBBB";
            chip.capacity = 128u * 1024u * 1024u;
            chip.addr_bytes = 4;
            return NOR_OK;
        default:
            return NOR_ERR_NOSFDP;              // 既不认识也没 SFDP
    }
}

int NorFlash::wait_busy(const norflash_chip& chip, uint32_t timeout_ms) const {
    uint32_t elapsed = 0;

    while (elapsed <= timeout_ms)
    {
        uint8_t tx[2] = {chip.regs[0].read_op, 0x0}; // command + dummy Byte
        uint8_t rx[2] = {0, 0};
        if (backend_.transfer(tx, rx, 2) != 0) {
            return NOR_ERR_IO;
        }

        uint8_t status = rx[1];
        bool busy = (status & (1 << chip.regs[0].wip_bit)) != 0;

        if (!busy) {
        if (chip.fail_reg.read_op != 0xFF) {
            uint8_t ftx[2] = {chip.fail_reg.read_op, 0x00}; // command + dummy Byte
            uint8_t frx[2] = {0, 0};
            if (backend_.transfer(ftx, frx, 2) != 0) {
                return NOR_ERR_IO;
            }
            uint8_t fsr = frx[1];
            if (fsr & (1 << chip.fail_reg.erase_fail_bit))   return NOR_ERR_ERASE_FAILED;
            if (fsr & (1 << chip.fail_reg.prog_fail_bit))    return NOR_ERR_PROG_FAILED;
            if (fsr & (1 << chip.fail_reg.protect_fail_bit)) return NOR_ERR_PROTECTED;
        }
        return NOR_OK;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(1));   // 每 1ms 轮询一次
    elapsed += 1;
    }
    return NOR_ERR_TIMEDOUT;
}

int NorFlash::write(const norflash_chip& chip, uint32_t addr, const uint8_t* buf, size_t len) const {
    if (addr >= chip.capacity || len > chip.capacity - addr) {
        return NOR_ERR_NOSPC;
    }

    const opcode_set& op = (chip.addr_bytes == 4) ? chip.op4 : chip.op3;

    size_t remaining = len;
    const uint8_t* src = buf;

    while (remaining > 0)
    {
        size_t chunk = remaining;
        size_t page_remain = chip.page_size - (addr % chip.page_size);
        if (chunk > page_remain) chunk = page_remain;

        // ①WREN
        uint8_t wren = op.wren;
        if (backend_.transfer(&wren, nullptr, 1) != 0) return NOR_ERR_IO;

        // ②Page Program
        uint8_t tx[1 + 4 + 256];  // 1Byte opcode + 4Bytes addr + 256Bytes data
        tx[0] = op.page_prog;
        for (int i = 0; i < chip.addr_bytes; ++i){
            tx[1 + i] = (addr >> (8 * (chip.addr_bytes - 1 - i))) & 0xFF;
        }
        for (size_t i = 0; i < chunk; ++i) {
            tx[1 + chip.addr_bytes + i] = src[i];
        }
        if (backend_.transfer(tx, nullptr, 1 + chip.addr_bytes + chunk) != 0)
            return NOR_ERR_IO;

        // ③wait_busy
        int ret = wait_busy(chip, kDefaultTimeoutMs);
        if (ret != NOR_OK) return ret;

        addr += chunk;
        src += chunk;
        remaining -= chunk;
    }
    return NOR_OK;
}

int NorFlash::read(const norflash_chip& chip, uint32_t addr, uint8_t* buf, size_t len) const {
    if (addr >= chip.capacity || len > chip.capacity - addr) {
        return NOR_ERR_NOSPC;
    }

    const opcode_set& op = (chip.addr_bytes == 4) ? chip.op4 : chip.op3;

    size_t max_payload = backend_.max_transfer_size() - 1 - chip.addr_bytes;
    if (max_payload == 0) return NOR_ERR_INVAL;

    size_t done = 0;
    while (done < len) {
        size_t n = len - done;
        if (n > max_payload) n = max_payload;

        std::vector<uint8_t> tx(1 + chip.addr_bytes + n, 0xFF);
        std::vector<uint8_t> rx(1 + chip.addr_bytes + n);
        tx[0] = op.read;
        uint32_t a = addr + (uint32_t)done;                 // ← 每块地址递增
        for (int i = 0; i < chip.addr_bytes; ++i) {
            tx[1 + i] = (a >> (8 * (chip.addr_bytes - 1 - i))) & 0xFF;
        }

        if (backend_.transfer(tx.data(), rx.data(), tx.size()) != 0) {
            return NOR_ERR_IO;
        }

        for (size_t i = 0; i < n; ++i) {
            buf[done + i] = rx[1 + chip.addr_bytes + i];
        }
        done += n;
    }
    return NOR_OK;
}

int NorFlash::erase(const norflash_chip& chip, uint32_t addr, size_t len, progress_fn progress) const {
    if (addr >= chip.capacity || len > chip.capacity - addr) {
        return NOR_ERR_NOSPC;
    }

    const opcode_set& op = (chip.addr_bytes == 4) ? chip.op4 : chip.op3;

    // 找最小擦除粒度（erase 表里 size_exp 最小的那一项）然后按照它对齐len
    uint32_t min_erase = 0;
    for (int i = 0; i < op.num_erase; ++i) {
        uint32_t s = 1u << op.erase[i].size_exp;
        if (min_erase == 0 || s < min_erase) min_erase = s;
    }
    if (min_erase == 0) return NOR_ERR_INVAL;   // 擦除表为空

    // 对齐：地址向下、末尾向上，让 [start, end) 覆盖 [addr, addr+len)
    uint64_t start = (uint64_t)addr & ~(uint64_t)(min_erase - 1);       // 向下对齐
    uint64_t end   = ((uint64_t)addr + len + min_erase - 1) & ~(uint64_t)(min_erase - 1); // 向上取整
    uint64_t a = start;
    uint64_t total = end - start;

    uint64_t remaining = total;
    while (remaining > 0)
    {
        const erase_entry* picked = nullptr;
        for (int i = op.num_erase - 1; i >= 0; --i)
        {
            uint32_t size = 1u << op.erase[i].size_exp;
            if ((a % size == 0) && (remaining >= size)) {
                picked = &op.erase[i];
                break;
            }
        }
        if (picked == nullptr) return NOR_ERR_INVAL;

        // ① WREN
        uint8_t wren = op.wren;
        if (backend_.transfer(&wren, nullptr, 1) != 0) return NOR_ERR_IO;

        // ② erase opcode + addr
        uint8_t tx[1 + 4];
        tx[0] = picked->cmd;
        for (int i = 0; i < chip.addr_bytes; ++i) {
            tx[1 + i] = (a >> (8 * (chip.addr_bytes - 1 - i))) & 0xFF;
        }
        if (backend_.transfer(tx, nullptr, sizeof(tx)) != 0) return NOR_ERR_IO;

        // ③ wait_busy
        int ret = wait_busy(chip, kEraseTimeoutMs);
        if (ret != NOR_OK) return ret;

        uint32_t size = 1u << picked->size_exp;
        a += size;
        remaining -= size;

        if (progress) progress((int)E_Operation::ERASE, (uint64_t)(a - start), total);
    }
    return NOR_OK;
}

int NorFlash::read_jedec_id(const norflash_chip& chip, uint32_t& id) const {
    uint8_t tx[4] = {chip.op3.rdid, 0x0, 0x0, 0x0};
    uint8_t rx[4] = {0};
    if (backend_.transfer(tx, rx, 4) != 0) return NOR_ERR_IO;

    id = ((rx[1] << 16) | (rx[2] << 8)| rx[3]);
    return NOR_OK;
}

int NorFlash::read_sfdp(const norflash_chip& chip, uint32_t addr, uint8_t* buf, size_t len) const {
    std::vector<uint8_t> tx(5 + len, 0xFF);  // [5Ah][addr×3][dummy][0xFF×len]
    std::vector<uint8_t> rx(5 + len);

    tx[0] = chip.op3.rdsfdp;
    tx[1] = (addr >> 16) & 0xFF;
    tx[2] = (addr >> 8) & 0xFF;
    tx[3] = addr & 0xFF;
    tx[4] = 0x00;
    if(backend_.transfer(tx.data(), rx.data(), tx.size()) != 0) return NOR_ERR_IO;

    for (size_t i = 0; i < len; i++) buf[i] = rx[5 + i];
    return NOR_OK;
}

int NorFlash::sfdp_find_param(const uint8_t* sfdp, size_t len, uint8_t id_lsb, uint8_t id_msb) const {
    if (len < 8) return NOR_ERR_NOSFDP;
    if (sfdp[0] != 'S' || sfdp[1] != 'F' || sfdp[2] != 'D' || sfdp[3] != 'P') {
        return NOR_ERR_NOSFDP;                 // 魔数不对
    }

    int nph = sfdp[6];                          // 参数头数量（0-based）
    for (int i = 0; i <= nph; i++) {
        const uint8_t* ph = sfdp + 8 + i * 8;   // 第 i 个参数头
        if (ph[0] == id_lsb && ph[7] == id_msb) {   // ID
            return ph[4] | (ph[5] << 8) | (ph[6] << 16);   // 表指针（小端）
        }
    }
    return NOR_ERR_NOSFDP;
}

int NorFlash::sfdp_find_bfp(const uint8_t* sfdp, size_t len) const {
    return sfdp_find_param(sfdp, len, 0x00, 0xFF);
}

uint32_t NorFlash::sfdp_decode_density(const uint8_t* d) {
    uint32_t temp = d[0] | (d[1] << 8) | (d[2] << 16) | ((uint32_t)d[3] << 24);
    uint64_t bits;
    if (temp & 0x80000000u) {
        bits = 1ULL << (temp & 0x7FFFFFFFu);
    } else {
        bits = (uint64_t)temp + 1;
    }
    return (uint32_t)(bits / 8);
}

/// 根据SFDP标准，一个参数表=DWORD=8Bytes
int NorFlash::sfdp_parse_bfp(norflash_chip& chip, const uint8_t* bfp, size_t len) {
    if (len < 8) return NOR_ERR_INVAL;

    uint8_t erase4k_op = bfp[1];                // 4KB Erase Instruction
    uint8_t addr_field = (bfp[2] >> 1) & 0x03;  // [18:17]：Address Bytes Number used in addressing flash array
    (void)addr_field;

    uint32_t capacity = sfdp_decode_density(bfp + 4);   // Flash Memory Density

    chip.capacity = capacity;
    chip.op3.erase[0].cmd = erase4k_op;
    chip.op3.erase[0].size_exp = 12;
    chip.addr_bytes = (capacity > 16u * 1024u * 1024u) ? 4 : 3;

    // DWORD 11
    // [7:4]=Page Size
    if (len >= 41) {
        uint8_t n = (bfp[40] >> 4) & 0x0F;
        if (n >= 5 && n <= 12) {
            chip.page_size = 1u << n;
        }
    }

    return NOR_OK;
}

int NorFlash::identify(norflash_chip& chip) {
    apply_jedec_default(chip);

    // ① 读 JEDEC ID
    uint32_t id;
    int ret = read_jedec_id(chip, id);
    if (ret != NOR_OK) return ret;
    chip.jedec_id = id;

    // 优先 SFDP
    ret = identify_sfdp(chip);
    if (ret == NOR_OK) return NOR_OK;

    // 否则 legacy 兜底
    return apply_legacy_chip(chip, id);
}

int NorFlash::identify_sfdp(norflash_chip& chip) {
    int ret = -1;
    // ② 读SFDP 头
    uint8_t hdr[8] = {0};
    ret = read_sfdp(chip, 0, hdr, 8);
    if (ret != NOR_OK) return ret;
    if (hdr[0] != 'S' || hdr[1] != 'F' || hdr[2] != 'D' || hdr[3] != 'P') {
        return NOR_ERR_NOSFDP;
    }

    // ③ 读头 + 全部参数头
    int nph = hdr[6];
    std::vector<uint8_t> headers(8 + (nph + 1) * 8);
    ret = read_sfdp(chip, 0, headers.data(), headers.size());
    if (ret != NOR_OK) return ret;

    int bfp_ptr = sfdp_find_bfp(headers.data(), headers.size());
    if (bfp_ptr < 0) return bfp_ptr;

    // ④ 读 BFP 表并解析
    uint8_t bfp[44] = {0};
    ret = read_sfdp(chip, (uint32_t)bfp_ptr, bfp, sizeof(bfp));
    if (ret != NOR_OK) return ret;

    // ⑤ 4-byte 指令表 (0xFF84)
    int b4a_ptr = sfdp_find_param(headers.data(), headers.size(), 0x84, 0xFF);
    if (b4a_ptr >= 0) {
        uint8_t b4a[8] = {0};
        if (read_sfdp(chip, (uint32_t)b4a_ptr, b4a, 8) == NOR_OK) {
            if (b4a[0] & (1u << 0)) chip.op4.read = 0x13;      // READ
            if (b4a[0] & (1u << 1)) chip.op4.fast_read = 0x0C; // FAST_READ
            if (b4a[0] & (1u << 6)) chip.op4.page_prog = 0x12; // PP
            chip.op4.erase[0].cmd = b4a[4];    // 4KB
            chip.op4.erase[1].cmd = b4a[5];    // 32KB
            chip.op4.erase[2].cmd = b4a[6];    // 64KB
        }
    }

    return sfdp_parse_bfp(chip, bfp, sizeof(bfp));
}

} // namespace norflash
