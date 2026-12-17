#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace norflash {

enum class E_Image_Format {
    BIN,
    BIT,
    NOTSUPPORT
};

struct image_info
{
    E_Image_Format format;
    uint64_t payload_offset;
    uint64_t payload_length;
    std::string design_name;   // 'a'
    std::string part_name;     // 'b'
    std::string date;          // 'c'
    std::string time;          // 'd'
};

/// @brief 判断file格式
/// @param filename
/// @return
E_Image_Format image_format_from_name(const std::string& filename);

/// @brief 解析文件，定位payload
/// @param filename
/// @param info
/// @return
int image_parse(const std::string& filename, image_info& info);

/// @brief 读文件
/// @param filename
/// @param offset: 偏移量
/// @param buf: buffer
/// @param length: 长度
/// @return
int file_read_at(const std::string& filename, uint64_t offset, uint8_t* buf, size_t length);

/// @brief 简单加载（适合数据量小时）
/// @param filename
/// @param payload
/// @return
int image_load(const std::string& filename, std::vector<uint8_t>& payload);

/// @brief 写文件（dump用）
/// @param filename
/// @param data
/// @param len
/// @return
int write_file(const std::string& filename, const uint8_t* data, size_t len);

} // namespace norflash
