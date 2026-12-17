#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <chrono>
#include <getopt.h>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <vector>
#include "norflash/norflash.h"
#include "spidev/spidev_backend.h"
#include "norflash/fileio.h"
using namespace norflash;

struct cli_options
{
    std::string spidev;     // -p
    char op = 0;            // 'i'/'r'/'w'/'E'/'v'
    std::string file;       // -r/-w/-v 的文件
    uint64_t addr = 0;      // -a
    uint64_t len = 0;       // -l (0=用默认值)
    bool has_len = false;
};

static int do_identify(NorFlash& flash, norflash_chip& chip);
static int do_read(NorFlash& flash, const norflash_chip& chip, const cli_options& opt);
static int do_write(NorFlash& flash, const norflash_chip& chip, const cli_options& opt);
static int do_erase(NorFlash& flash, const norflash_chip& chip, const cli_options& opt);
static int do_verify(NorFlash& flash, const norflash_chip& chip, const cli_options& opt);
static int do_dump(NorFlash& flash, const norflash_chip& chip, const cli_options& opt);
static void cli_usage(const char* name);
static const char *error_str(int error);

static std::chrono::steady_clock::time_point sTime;
// 操作进度打印
static void print_progress(int operation, uint64_t done, uint64_t total) {
    if (total == 0) return;
    std::string opt = operation == (int)E_Operation::ERASE ? "erase" :
                        operation == (int)E_Operation::READ ? "read" :
                        operation == (int)E_Operation::WRITE ? "write" : "";

    auto eTime = std::chrono::steady_clock::now();
    auto s  = std::chrono::duration_cast<std::chrono::seconds>(eTime - sTime).count();
    fprintf(stderr, "\r %s: %llu/%llu (%d%%)  use time=%ds", opt.c_str(),
            (unsigned long long)done, (unsigned long long)total,
            (int)(done * 100 / total), s);
}

int main(int argc, char* argv[]) {

    int retOpt;
    struct cli_options opt;
	static const char optstring[] = "p:ir:w:Ev:a:l:hD";
	static const struct option long_opts[] = {
        {"spidev",   required_argument, nullptr, 'p'},
        {"identify", no_argument,       nullptr, 'i'},
        {"read",     required_argument, nullptr, 'r'},
        {"write",    required_argument, nullptr, 'w'},
        {"erase",    no_argument,       nullptr, 'E'},
        {"verify",   required_argument, nullptr, 'v'},
        {"address",  required_argument, nullptr, 'a'},
        {"length",   required_argument, nullptr, 'l'},
        {"help",     no_argument,       nullptr, 'h'},
        {"dump",     no_argument,       nullptr, 'D'},
        {nullptr, 0, nullptr, 0},       // 结束标记
    };

    while ((retOpt = getopt_long(argc, argv, optstring, long_opts, nullptr)) != -1)
    {
        switch (retOpt)
        {
        case 'p': opt.spidev = optarg; break;
        case 'i': opt.op = 'i'; break;
        case 'r': opt.op = 'r';  opt.file = optarg; break;
        case 'w': opt.op = 'w';  opt.file = optarg; break;
        case 'E': opt.op = 'E'; break;
        case 'D': opt.op = 'D'; break;
        case 'v': opt.op = 'v'; opt.file = optarg; break;
        case 'a': opt.addr = strtoull(optarg, nullptr, 0); break;
        case 'l': opt.len = strtoull(optarg, nullptr, 0); opt.has_len = true; break;
        case 'h': cli_usage(argv[0]); return 0;
        case '?': /* 未识别选项或缺参数 */ cli_usage(argv[0]); return 1;
        default:  cli_usage(argv[0]); return 1;
        }
    }

    if (opt.spidev.empty()) {
        fprintf(stderr, "[E]: missing -p <spidev>\n");
        cli_usage(argv[0]);
        return 1;
    }
    if (opt.op == 0)
    {
        fprintf(stderr, "[E]: missing  (-i/-r/-w/-E/-v)\n");
        cli_usage(argv[0]);
        return 1;
    }
    if ((opt.op == 'r' || opt.op == 'w' || opt.op == 'v') && opt.file.empty()) {
        fprintf(stderr, "[E]: need file\n"); return 1;
    }

    // spidev
    SpidevBackend backend;
    if (backend.open(opt.spidev.c_str()) != 0) {
        std::cerr << "open " << opt.spidev << " failed" << std::endl;
        return 1;
    }

    NorFlash flash(backend);
    norflash_chip chip = {};

    int ret;
    std::string info = "identify";
    if ((ret = do_identify(flash, chip)) != 0) {
        std::cerr << "chip identify failed " << error_str(ret) << std::endl;
        goto out;
    }
    std::cout << "Infomation " << std::endl;
    std::cout << "JEDEC ID: 0x" << std::hex << chip.jedec_id << std::dec << std::endl;
    std::cout << "capacity: " << chip.capacity / 1024 / 1024 << " MB" << std::endl;
    std::cout << "addr_bytes: " << (int)chip.addr_bytes << std::endl;
    std::cout << "page_size: " << (int)chip.page_size << std::endl;
    std::cout << "start address = " << (unsigned long long)opt.addr <<
    " and length = " << (unsigned long long)opt.len << std::endl << std::endl ;

    std::cout << "Status " << std::endl;
    // do_option
    switch (opt.op)
    {
        case 'i': break;
        case 'r':
            info = "read";
            ret = do_read(flash, chip, opt);
            break;
        case 'w':
            info = "write";
            ret = do_write(flash, chip, opt);
            break;
        case 'E':
            info = "erase";
            ret = do_erase(flash, chip, opt);
            break;
        case 'v':
            info = "verify";
            ret = do_verify(flash, chip, opt);
            break;
        case 'D':
            info = "dump";
            ret = do_dump(flash, chip, opt);
            break;
    }
    std::cout << " \n " << info << " " << error_str(ret) << std::endl;

out:
    backend.close();
    return 0;
}

int do_identify(NorFlash &flash, norflash_chip &chip)
{
    return flash.identify(chip);
}

int do_read(NorFlash &flash, const norflash_chip &chip, const cli_options &opt)
{
    uint64_t addr = opt.addr;
    size_t len =  opt.has_len ? opt.len : (chip.capacity - addr);
    if (addr + len > chip.capacity) {
        return NOR_ERR_NOSPC;
    }

    FILE *f = fopen(opt.file.c_str(), "wb");
    if (!f) return NOR_ERR_IO;

    sTime = std::chrono::steady_clock::now();
    constexpr size_t kChunk =  64 * 1024;  // 64KB
    std::vector<uint8_t> buf(kChunk);
    uint64_t done = 0;
    while (done < len)
    {
        size_t n = (size_t)std::min<uint64_t>(kChunk, len - done);
        int ret = flash.read(chip, addr + done, buf.data(), n);
        if (ret != NOR_OK) { fclose(f); return ret; }

        if (fwrite(buf.data(), 1, n, f) != n) {fclose(f); return NOR_ERR_IO;}
        done += n;

        auto eTime = std::chrono::steady_clock::now();
        auto s  = std::chrono::duration_cast<std::chrono::seconds>(eTime - sTime).count();
        fprintf(stderr, "\r read : %llu/%llu (%d%%) use time=%ds", (unsigned long long)done,
                   (unsigned long long)len, (int)(done * 100 / len), s);
    }

    if (fflush(f) != 0) {fclose(f); return NOR_ERR_IO;}
    if (::fsync(::fileno(f)) != 0) {fclose(f); return NOR_ERR_IO;}
    fprintf(stderr, "\n");
    fclose(f);
    return NOR_OK;
}

int do_write(NorFlash &flash, const norflash_chip &chip, const cli_options &opt) {
    image_info info;
    std::string srcfile = opt.file;
    int ret = image_parse(srcfile, info);
    if (ret != NOR_OK) return ret;

    uint64_t addr = opt.addr;
    size_t len =  info.payload_length;
    if (addr + len > chip.capacity) {
        return NOR_ERR_NOSPC;
    }

    if (info.format == E_Image_Format::BIT) {
        std::cout << "bitstream infomation \n";
        std::cout << "design_name: \t" << info.design_name << std::endl;
        std::cout << "part_name: \t" << info.part_name << std::endl;
        std::cout << "date: \t\t" << info.date << std::endl;
        std::cout << "time: \t\t" << info.time << std::endl;
    }

    sTime = std::chrono::steady_clock::now();
    // ① 擦除
    ret = flash.erase(chip, addr, len, print_progress);
    if (ret != NOR_OK) return ret;
    fprintf(stderr, "\n");

    sTime = std::chrono::steady_clock::now();
    constexpr size_t kChunk = 64 * 1024; // 64KB
    std::vector<uint8_t> payload(kChunk);
    size_t done = 0;
    while (done < len)
    {
        size_t n = (size_t)std::min<uint64_t>(kChunk, info.payload_length - done);
        payload.resize(n);
        ret = file_read_at(srcfile, info.payload_offset + done, payload.data(), n);
        if (ret != NOR_OK) return NOR_ERR_IO;

        ret = flash.write(chip, addr + done, payload.data(), n);
        if (ret != NOR_OK) return NOR_ERR_IO;

        done += n;

        auto eTime = std::chrono::steady_clock::now();
        auto s  = std::chrono::duration_cast<std::chrono::seconds>(eTime - sTime).count();
        fprintf(stderr, "\r write : %llu/%llu (%d%%) use time=%ds", (unsigned long long)done,
                   (unsigned long long)len, (int)(done * 100 / len), s);
    }

    return NOR_OK;
}

int do_erase(NorFlash &flash, const norflash_chip &chip, const cli_options &opt) {
    uint64_t addr = opt.addr;
    size_t len =  opt.has_len ? opt.len : (chip.capacity - addr);

    sTime = std::chrono::steady_clock::now();
    return flash.erase(chip, addr, len, print_progress);
}

int do_verify(NorFlash &flash, const norflash_chip &chip, const cli_options &opt) {

    image_info info;
    std::string srcfile = opt.file;
    int ret = image_parse(srcfile, info);
    if (ret != NOR_OK) return ret;

    uint64_t addr = opt.addr;
    size_t len =  info.payload_length;
    if (addr + len > chip.capacity) {
        return NOR_ERR_NOSPC;
    }

    sTime = std::chrono::steady_clock::now();
    constexpr size_t kChunk = 64 * 1024; // 64KB
    std::vector<uint8_t> image(kChunk);
    std::vector<uint8_t> idle(kChunk);
    size_t done = 0;
    while (done < len)
    {
        size_t n = (size_t)std::min<uint64_t>(kChunk, info.payload_length - done);
        image.resize(n);
        ret = file_read_at(srcfile, info.payload_offset + done, image.data(), n);
        if (ret != NOR_OK) return NOR_ERR_IO;

        idle.resize(n);
        ret = flash.read(chip, addr + done, idle.data(), n);
        if (ret != NOR_OK) return NOR_ERR_IO;

        for (size_t i = 0; i < n; i++)
        {
            if (image[i] != idle[i]) {
                uint64_t bad_addr = addr + done + i;

                int show = (n - i) > 10 ? n-i : 10;

                for (int j = 0; j < show; j++)
                {
                    std::cout << "  0x" << std::hex << (bad_addr + j) << std::dec
                         << "  expected " << std::hex << (int)image[i + j] << std::dec
                         << "  actual "   << std::hex << (int)idle[i + j]  << std::dec << std::endl;
                }
                return NOR_ERR_VERIFY_MISMATCH;
            }
        }

        done += n;

        auto eTime = std::chrono::steady_clock::now();
        auto s  = std::chrono::duration_cast<std::chrono::seconds>(eTime - sTime).count();
        fprintf(stderr, "\r read : %llu/%llu (%d%%) use time=%ds", (unsigned long long)done,
                   (unsigned long long)len, (int)(done * 100 / len), s);
    }

    return NOR_OK;
}

int do_dump(NorFlash &flash, const norflash_chip &chip, const cli_options &opt)
{
    uint64_t addr = opt.addr;
    size_t len =  opt.has_len ? opt.len : (chip.capacity - addr);
    if (addr + len > chip.capacity) {
        return NOR_ERR_NOSPC;
    }

    constexpr size_t line =  0x10;  // 10B
    std::vector<uint8_t> buf(line);
    uint64_t done = 0;
    while (done < len)
    {
        int n = (int)std::min<uint64_t>(line, len - done);
        int ret = flash.read(chip, addr + done, buf.data(), n);
        if (ret != NOR_OK) return ret;

        std::cout << ' ' << std::hex << std::setw(8) << std::setfill('0') << done << ' ';
        for (int i = 0; i < line; i++)
        {
            if (i != 0) std::cout << ' ';
            std::cout << std::setw(2) << static_cast<unsigned>(buf[i]);
        }
        std::cout << '\n';

        done += n;
    }

    return NOR_OK;
}

void cli_usage(const char *name) {
    printf("Usage: %s -p <spidev> [operation] [option]\n\n", name);

	printf(
        "operations:\n"
        "\t-i, --identify                      identify the flash chip\n"
        "\t-r, --read <file>                   read flash ROM contents to file\n"
        "\t-w, --write <file>                  write flash ROM contents from file\n"
        "\t-v, --verify <file>                 verify flash ROM contents against file\n"
        "\t-E, --erase                         erase the flash ROM chip\n"
        "\t-D, --dump                          dump the flash ROM contents to consloe\n"
        "options:\n"
        "\t-p, --spidev <dev>                  specify the programmer device (*required)\n"
        "\t-a, --address <addr>                specify the programmer base address\n"
        "\t-l, --length <len>                  specify the programmer length\n"
        "\t-h, --help                          print this help\n");
}

const char *error_str(int error) {
    switch (error)
    {
        case NOR_OK: return "ok";
        case NOR_ERR_INVAL: return "invalid argument";
        case NOR_ERR_NOSPC: return "out of space";
        case NOR_ERR_IO: return "I/O error";
        case NOR_ERR_TIMEDOUT: return "timed out";
        case NOR_ERR_NOSFDP: return "no SFDP";
        case NOR_ERR_ERASE_FAILED: return "erase failed";
        case NOR_ERR_PROG_FAILED: return "program failed";
        case NOR_ERR_PROTECTED: return "protected";
        case NOR_ERR_VERIFY_MISMATCH: return "verify mismatch";
        case NOR_ERR_FORMAT: return "format error";
        default: return "unknown error code!";
    }
}
