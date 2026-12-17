#pragma once
#include <cstdint>
#include <functional>
#include "norflash/norflash_chip.h"
#include "norflash/spi_backend.h"
#include "norflash/error.h"

namespace norflash {

    enum class E_Operation {
        READ,
        WRITE,
        ERASE
    };

    using progress_fn = std::function<void(int opt, uint64_t done, uint64_t total)>; // 进度回调

    class NorFlash {
    public:
        explicit NorFlash(SpiBackend& backend) : backend_(backend) {}

        // 等芯片空闲（轮询 WIP 位），超时返回 NOR_ERR_TIMEDOUT
        int wait_busy(const norflash_chip& chip, uint32_t timeout_ms) const;

        int write(const norflash_chip& chip, uint32_t addr, const uint8_t* buf, size_t len) const ;

        int read(const norflash_chip& chip, uint32_t addr, uint8_t* buf, size_t len) const ;

        int erase(const norflash_chip& chip, uint32_t addr, size_t len, progress_fn progress = nullptr) const ;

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
