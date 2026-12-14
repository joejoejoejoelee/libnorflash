#include <iostream>
#include "norflash/norflash.h"
#include "mock/mock_spi_backend.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

int main() {
    using namespace norflash;

    norflash_chip chip = {};
    chip.capacity = 1024 * 1024;
    chip.page_size = 256;
    chip.addr_bytes = 3;
    chip.op3.rdid = 0x9F;
    chip.op3.rdsfdp = 0x5A;

    MockSpiBackend mock;
    mock.responses[0x9F] = {0x00, 0xC2, 0x20, 0x18};  // 9Fh → Macronix ID
    mock.sfdp_space = {
       'S','F','D','P', 0x00, 0x01, 0x00, 0xFF,   // 头：魔数+minor+major+NPH+access
       0x00, 0x00, 0x01, 0x09,                    // 参数头：ID LSB=00, minor, major, length
       0x30, 0x00, 0x00, 0xFF                     // PTP=0x30 + ID MSB=FF
   };
    NorFlash flash(mock);

    uint32_t id;
    CHECK(flash.read_jedec_id(chip, id) == NOR_OK);
    CHECK(id == 0xC22018);

    uint8_t sfdp[16] = {0};
    CHECK(flash.read_sfdp(chip, 0, sfdp, 16) == NOR_OK);
    CHECK(flash.sfdp_find_bfp(sfdp, 16) == 0x30);         // 找到 BFP，指针 = 0x30

    std::cout << "test_sfdp: PASS" << std::endl;
    return 0;
}
