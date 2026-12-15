#pragma once

#include "common.h"

namespace sgs {
namespace crypto {

// 自实现的 SHA-256（FIPS 180-4），不依赖第三方库。

// 计算数据的 SHA-256 摘要，返回 32 字节原始结果
std::string sha256Raw(const std::string& data);

// 计算 SHA-256 摘要，返回 64 位小写十六进制字符串
std::string sha256Hex(const std::string& data);

}
}
