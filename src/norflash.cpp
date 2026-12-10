#include "norflash/norflash.h"
#include <chrono>
#include <thread>

namespace norflash {
    static const uint32_t kDefaultTimeoutMs = 1000;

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

} // namespace norflash
