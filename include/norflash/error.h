#pragma once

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
    NOR_ERR_FORMAT = -10,
};

}
