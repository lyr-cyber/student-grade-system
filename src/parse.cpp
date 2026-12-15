#include "parse.h"

#include "utils.h"

namespace sgs {
namespace parse {

namespace {

// 普通字段去除首尾空白；引号包裹的字段去掉首尾引号，
// 并把连续两个引号 "" 还原为一个引号。未闭合的引号按普通文本处理。
std::string normalizeField(const std::string& raw) {
    std::string field = util::trim(raw);
    if (field.size() < 2 || field.front() != '"' || field.back() != '"') {
        return field;
    }
    std::string inner = field.substr(1, field.size() - 2);
    std::string out;
    out.reserve(inner.size());
    for (size_t i = 0; i < inner.size(); ++i) {
        if (inner[i] == '"' && i + 1 < inner.size() &&
            inner[i + 1] == '"') {
            out.push_back('"');
            ++i;
        } else {
            out.push_back(inner[i]);
        }
    }
    return out;
}

}  // namespace

char detectDelimiter(const std::string& line) {
    int tabs = 0;
    int pipes = 0;
    int commas = 0;
    bool inQuotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                ++i;  // 跳过转义引号 ""，不改变引号状态
                continue;
            }
            inQuotes = !inQuotes;
            continue;
        }
        if (inQuotes) continue;  // 引号内的分隔符不参与统计
        if (c == '\t') {
            ++tabs;
        } else if (c == '|') {
            ++pipes;
        } else if (c == ',') {
            ++commas;
        }
    }
    if (tabs > 0) return '\t';
    if (pipes > 0) return '|';
    return ',';
}

std::vector<std::string> splitRow(const std::string& line, char delimiter) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += "\"\"";
                    ++i;
                } else {
                    current.push_back('"');
                    inQuotes = false;
                }
            } else {
                current.push_back(c);
            }
            continue;
        }
        if (c == '"') {
            inQuotes = true;
            current.push_back('"');
            continue;
        }
        if (c == delimiter) {
            fields.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    fields.push_back(current);
    for (auto& field : fields) field = normalizeField(field);
    return fields;
}

std::vector<std::string> splitRow(const std::string& line) {
    return splitRow(line, detectDelimiter(line));
}

}
}
