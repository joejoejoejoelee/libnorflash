#include "norflash/error.h"
#include "norflash/fileio.h"
#include <fstream>
#include <unistd.h>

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
    if (size < 2) return NOR_ERR_FORMAT;

    size_t pos = 2;
    uint16_t hdr_len = (data[0] << 8) | data[1];
    size_t hdr_end = 2 + hdr_len;
    if (hdr_end > size) return NOR_ERR_FORMAT;

    while (pos + 3 <= hdr_end)
    {
        uint8_t key = data[pos];
        uint16_t field_len = (data[pos + 1] << 8) | data[pos + 2];
        pos += 3;

        if (key == 'e') {                                // 位流长度字段
            if (pos + 4 > hdr_end) return NOR_ERR_FORMAT;
            uint32_t bit_len = (uint32_t)((data[pos] << 24) | (data[pos+1] << 16)
                                    | (data[pos+2] << 8) | data[pos+3]);
            info.payload_offset = pos + 4;               // 位流数据紧跟其后
            info.payload_length = bit_len;
            return NOR_OK;
        }
        pos += field_len;                                // 跳过其它字段的数据
    }
    return NOR_ERR_FORMAT;                               // 没找到 'e'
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

    uint8_t hdr2[2] = {0};
    f.read(reinterpret_cast<char*>(hdr2), 2);
    if (f.gcount() != 2) return NOR_ERR_FORMAT;
    uint16_t hdr_len = (uint16_t)((hdr2[0] << 8) | hdr2[1]);

    std::vector<uint8_t> header(2 + hdr_len);
    header[0] = hdr2[0];
    header[1] = hdr2[1];
    f.read(reinterpret_cast<char*>(header.data() + 2), hdr_len);
    if (f.gcount() != (std::streamsize)hdr_len) return NOR_ERR_FORMAT;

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
