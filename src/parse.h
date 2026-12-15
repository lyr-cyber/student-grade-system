#pragma once

#include "common.h"

namespace sgs {
namespace parse {

// 根据行内容自动判断分隔符：制表符 > 竖线 > 逗号（默认）
char detectDelimiter(const std::string& line);

// 按指定分隔符解析一行；字段首尾空白会被去除
std::vector<std::string> splitRow(const std::string& line, char delimiter);

// 自动判断分隔符后解析一行
std::vector<std::string> splitRow(const std::string& line);

}
}
