#include <iostream>
#include <vector>
#include <cstdio>
#include "norflash/fileio.h"
#include "norflash/error.h"

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; return 1; } \
} while (0)

using namespace norflash;

// 手工构造一个假 .bit 文件内容（返回完整字节）
static std::vector<uint8_t> build_fake_bit(const std::vector<uint8_t>& bitstream) {
    std::vector<uint8_t> body;   // 头部 body（不含前 2 字节长度）

    // 'a' 字段：key='a'，长度=4，数据="test"
    body.push_back('a');
    body.push_back(0x00); body.push_back(0x04);          // 长度 4（big-endian）
    body.insert(body.end(), {'t', 'e', 's', 't'});

    // 'e' 字段：key='e'，长度=4，数据=位流长度（4 字节 big-endian）
    uint32_t bitlen = (uint32_t)bitstream.size();
    body.push_back('e');
    body.push_back(0x00); body.push_back(0x04);          // 长度 4
    body.push_back((bitlen >> 24) & 0xFF);
    body.push_back((bitlen >> 16) & 0xFF);
    body.push_back((bitlen >> 8) & 0xFF);
    body.push_back(bitlen & 0xFF);

    // 拼完整 .bit = [2 字节头长度][body][bitstream]
    std::vector<uint8_t> bit_file;
    uint16_t hdr_len = (uint16_t)body.size();
    bit_file.push_back((hdr_len >> 8) & 0xFF);
    bit_file.push_back(hdr_len & 0xFF);
    bit_file.insert(bit_file.end(), body.begin(), body.end());
    bit_file.insert(bit_file.end(), bitstream.begin(), bitstream.end());
    return bit_file;
}

int main() {
    // —— T1：.bin 直接读 ——
    std::vector<uint8_t> bin = {0x00, 0x11, 0x22, 0x33, 0xFF};
    CHECK(write_file("/tmp/test.bin", bin.data(), bin.size()) == NOR_OK);   // 顺带测 write_file

    std::vector<uint8_t> payload;
    CHECK(image_load("/tmp/test.bin", payload) == NOR_OK);
    CHECK(payload == bin);

    // —— T2：.bit 解析 ——
    std::vector<uint8_t> bitstream = {0xFF, 0xFF, 0xAA, 0x99, 0x55, 0x66, 0x11, 0x22};
    std::vector<uint8_t> bit_file = build_fake_bit(bitstream);
    CHECK(write_file("/tmp/test.bit", bit_file.data(), bit_file.size()) == NOR_OK);

    image_info info;
    CHECK(image_parse("/tmp/test.bit", info) == NOR_OK);
    CHECK(info.format == E_Image_Format::BIT);
    CHECK(info.payload_length == bitstream.size());     // 长度 = 8

    payload.clear();
    CHECK(image_load("/tmp/test.bit", payload) == NOR_OK);
    CHECK(payload == bitstream);                        // 载荷 == 位流，不含头部

    // —— T3：坏 .bit（缺 'e' 字段）——
    std::vector<uint8_t> bad = {0x00, 0x06,            // 头长度 6
                                'a', 0x00, 0x04, 't','e','s','t'};  // 只有 'a'，没 'e'
    CHECK(write_file("/tmp/bad.bit", bad.data(), bad.size()) == NOR_OK);
    CHECK(image_parse("/tmp/bad.bit", info) == NOR_ERR_FORMAT);

    // 清理
    std::remove("/tmp/test.bin");
    std::remove("/tmp/test.bit");
    std::remove("/tmp/bad.bit");

    std::cout << "test_fileio: PASS" << std::endl;
    return 0;
}
