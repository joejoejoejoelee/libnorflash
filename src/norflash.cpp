#include "norflash/norflash.h"
#include <chrono>
#include <thread>

namespace norflash {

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

} // namespace norflash
