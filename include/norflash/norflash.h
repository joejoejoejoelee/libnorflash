#pragma once
#include <cstdint>
#include "norflash/norflash_chip.h"
#include "norflash/spi_backend.h"

namespace norflash {

    enum ERROR {
        NOR_OK = 0,
        NOR_ERR_INVAL = -1,
        NOR_ERR_NOSPC = -2,
        NOR_ERR_IO = -3,
        NOR_ERR_TIMEDOUT = -4,
        NOR_ERR_NOSFDP = -5,
        NOR_ERR_ERASE_FAILED = -6,
        NOR_ERR_PROG_FAILED = -7,
        NOR_ERR_PROTECTED = -8,
        NOR_ERR_VERIFY_MISMATCH = -9,
    };

    class NorFlash {
    public:
        explicit NorFlash(SpiBackend& backend) : backend_(backend) {}

        // 等芯片空闲（轮询 WIP 位），超时返回 NOR_ERR_TIMEDOUT
        int wait_busy(const norflash_chip& chip, uint32_t timeout_ms) const;

        int write(const norflash_chip& chip, uint32_t addr, const uint8_t* buf, size_t len) const ;

        int read(const norflash_chip& chip, uint32_t addr, uint8_t* buf, size_t len) const ;

        int erase(const norflash_chip& chip, uint32_t addr, size_t len) const ;

        int read_jedec_id(const norflash_chip& chip, uint32_t& id) const ;

        int read_sfdp(const norflash_chip& chip, uint32_t addr, uint8_t* buf, size_t len) const ;

        int sfdp_find_bfp(const uint8_t* sfdp, size_t len) const ;
        int sfdp_find_param(const uint8_t* sfdp, size_t len, uint8_t id_lsb, uint8_t id_msb) const;

        uint32_t sfdp_decode_density(const uint8_t* d) ;

        int sfdp_parse_bfp(norflash_chip& chip, const uint8_t* bfp, size_t len);

        int identify(norflash_chip& chip);
    private:
        int identify_sfdp(norflash_chip& chip);
    private:
        SpiBackend& backend_;
    };

} // namespace norflash
