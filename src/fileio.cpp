#include "norflash/error.h"
#include "norflash/fileio.h"
#include <fstream>
#include <unistd.h>
#include <iostream>

namespace norflash {

/*
    .bit (Xilinx bitstream)
    字节 0~1: 头部长度（2B big-endian）
    头部（header）: [key(1B) + length(2B big-endian) + data]
            'a': 设计名
            'b': 器件名
            'c': 日期
            'd': 时间
            'e': 位流长度
*/
static int parse_bit_header(const uint8_t* data, size_t size, image_info& info) {
    // ① 定位 'a' 键：前导 preamble 长度不固定，扫前 32 字节找 0x61 + 合理长度
    size_t pos = 0;
    bool found = false;
    for (; pos + 3 <= size && pos < 32; ++pos) {
        if (data[pos] == 'a') {
            uint16_t l = (uint16_t)((data[pos + 1] << 8) | data[pos + 2]);
            if (l > 0 && l < 1024) { found = true; break; }   // 设计名长度合理
        }
    }
    if (!found) return NOR_ERR_FORMAT;

    // ② 逐字段解析
    while (pos + 3 <= size) {
        uint8_t key = data[pos];

        if (key == 'e') {   // 'e'：key + 4 字节位流长度（无 2 字节长度前缀）
            if (pos + 5 > size) return NOR_ERR_FORMAT;
            uint32_t bit_len = (uint32_t)((data[pos + 1] << 24) | (data[pos + 2] << 16) |
                                            (data[pos + 3] << 8) | data[pos + 4]);
            info.payload_offset = pos + 5;
            info.payload_length = bit_len;
            return NOR_OK;
        }

        if (key != 'a' && key != 'b' && key != 'c' && key != 'd') return NOR_ERR_FORMAT;

        uint16_t flen = (uint16_t)((data[pos + 1] << 8) | data[pos + 2]);
        if (pos + 3 + flen > size) return NOR_ERR_FORMAT;

        const char* s = reinterpret_cast<const char*>(data + pos + 3);
        size_t slen = flen;
        while (slen > 0 && s[slen - 1] == '\0') --slen;   // 去掉末尾 NUL
        switch (key) {
            case 'a': info.design_name.assign(s, slen); break;
            case 'b': info.part_name.assign(s, slen);  break;
            case 'c': info.date.assign(s, slen);       break;
            case 'd': info.time.assign(s, slen);       break;
            default: break;
        }

        pos += 3 + flen;
    }
    return NOR_ERR_FORMAT;   // 没找到 'e'
}

static bool looks_like_raw_bitstream(const std::string& filename) {
    std::ifstream f(filename.c_str(), std::ios::binary);
    if (!f.is_open()) return false;

    uint8_t head[2] = {0};
    f.read(reinterpret_cast<char*>(head), 2);
    if (f.gcount() < 2) return false;

    return head[0] == 0xFF && head[1] == 0xFF;   // 裸 bitstream 的 preamble
}

E_Image_Format image_format_from_name(const std::string& filename) {
    auto const pos = filename.find_last_of('.');
    if (pos == std::string::npos) return E_Image_Format::NOTSUPPORT;

    const auto format = filename.substr(pos + 1);
    if (format.compare("bit") == 0)         return E_Image_Format::BIT;
    else if (format.compare("bin") == 0)    return E_Image_Format::BIN;
    else                                    return E_Image_Format::NOTSUPPORT;
}

int image_parse(const std::string& filename, image_info& info) {
    E_Image_Format format = image_format_from_name(filename);
    if (format == E_Image_Format::NOTSUPPORT) return NOR_ERR_FORMAT;
    if (format == E_Image_Format::BIT && looks_like_raw_bitstream(filename)) {
        format = E_Image_Format::BIN;
    }

    info.format = format;
    // .bin格式文件 payload=整个文件
    if (info.format == E_Image_Format::BIN) {
        std::ifstream f(filename.c_str(), std::ios::binary | std::ios::ate);
        if (!f.is_open()) return NOR_ERR_IO;

        std::streamoff size = f.tellg();
        if (size < 0) return NOR_ERR_IO;

        info.payload_offset = 0;
        info.payload_length = (uint64_t)size;
        return NOR_OK;
    }

    // .bit 读取2字节头长度，再读完成数据
    std::ifstream f(filename.c_str(), std::ios::binary);
    if (!f.is_open()) return NOR_ERR_IO;

    constexpr size_t kHeaderCap = 1024;   // .bit 头通常 < 200 字节，1024 足够
    std::vector<uint8_t> header(kHeaderCap);
    f.read(reinterpret_cast<char*>(header.data()), header.size());
    std::streamsize got = f.gcount();
    if (got < 2) return NOR_ERR_FORMAT;
    header.resize((size_t)got);           // 缩到实际读到的字节数

    return parse_bit_header(header.data(), header.size(), info);
}

int file_read_at(const std::string& filename, uint64_t offset, uint8_t* buf, size_t length) {
    if (buf == nullptr && length != 0) return NOR_ERR_INVAL;

    std::ifstream f(filename.c_str(), std::ios::binary);
    if (!f.is_open()) return NOR_ERR_IO;

    // 越界检查
    f.seekg(0, std::ios::end);
    std::streamoff file_size = f.tellg();
    if (file_size < 0 || offset + length > (uint64_t)file_size) {
        return NOR_ERR_INVAL;
    }

    f.seekg((std::streamoff)offset, std::ios::beg);
    f.read(reinterpret_cast<char*>(buf), (std::streamsize)length);
    if (f.gcount() != (std::streamsize)length) return NOR_ERR_IO;
    return NOR_OK;
}

int image_load(const std::string& filename, std::vector<uint8_t>& payload) {
    image_info info;
    int ret = image_parse(filename, info);
    if (ret != NOR_OK) return ret;

    payload.resize((size_t)info.payload_length);
    if (info.payload_length == 0) return NOR_OK;

    return file_read_at(filename, info.payload_offset, payload.data(), payload.size());
}

int write_file(const std::string& filename, const uint8_t* data, size_t len) {
    if (filename.empty()) return NOR_ERR_IO;

    FILE* f = std::fopen(filename.c_str(), "wb");
    if (f == nullptr) return NOR_ERR_IO;

    int ret = NOR_OK;
    if (len > 0 && std::fwrite(data, 1, len, f) != len) {
        ret = NOR_ERR_IO;
        goto out;
    }
    if (std::fflush(f) != 0) {
        ret = NOR_ERR_IO;
        goto out;
    }
    if (::fsync(::fileno(f)) != 0) {
        ret = NOR_ERR_IO;
    }

out:
    if (std::fclose(f) != 0) ret = NOR_ERR_IO;
    return ret;
}

} // namespace norflash
