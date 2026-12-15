#include "sha256.h"
#include "test_framework.h"

using namespace sgs;

// 测试向量来自 FIPS 180-4 示例及 Python hashlib 交叉验证
SGS_TEST(sha256_standard_test_vectors) {
    SGS_CHECK_EQ(
        crypto::sha256Hex(""),
        std::string(
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    SGS_CHECK_EQ(
        crypto::sha256Hex("abc"),
        std::string(
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    SGS_CHECK_EQ(
        crypto::sha256Hex(
            "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
        std::string(
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

SGS_TEST(sha256_handles_block_boundaries) {
    // 55 字节：填充刚好不需要额外分组
    SGS_CHECK_EQ(
        crypto::sha256Hex(std::string(55, 'a')),
        std::string(
            "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"));
    // 56 字节：填充需要额外增加一个分组
    SGS_CHECK_EQ(
        crypto::sha256Hex(std::string(56, 'a')),
        std::string(
            "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"));
    // 64 字节：恰好一个完整分组
    SGS_CHECK_EQ(
        crypto::sha256Hex(std::string(64, 'a')),
        std::string(
            "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"));
}

SGS_TEST(sha256_handles_utf8_text) {
    SGS_CHECK_EQ(
        crypto::sha256Hex("学生成绩"),
        std::string(
            "f1245d04256b416a7f24fa22ce4702de9f931f7b469e3131a4c390277c550801"));
}

SGS_TEST(sha256_raw_matches_hex) {
    std::string raw = crypto::sha256Raw("abc");
    SGS_CHECK_EQ(raw.size(), size_t(32));
    static const char kHexDigits[] = "0123456789abcdef";
    std::string hex;
    for (unsigned char c : raw) {
        hex.push_back(kHexDigits[c >> 4]);
        hex.push_back(kHexDigits[c & 0x0F]);
    }
    SGS_CHECK_EQ(hex, crypto::sha256Hex("abc"));
}
