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

// 把字段编码为一行 CSV：字段含分隔符类字符（分隔符、|、制表符、引号、换行）
// 或首尾空白时用英文双引号包裹，字段内的 " 写成 ""；结果可被 splitRow 原样还原
std::string joinRow(const std::vector<std::string>& fields,
                    char delimiter = ',');

}
}
