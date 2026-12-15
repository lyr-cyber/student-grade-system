#include "parse.h"

#include "utils.h"

namespace sgs {
namespace parse {

char detectDelimiter(const std::string& line) {
    if (line.find('\t') != std::string::npos) return '\t';
    if (line.find('|') != std::string::npos) return '|';
    return ',';
}

std::vector<std::string> splitRow(const std::string& line, char delimiter) {
    std::vector<std::string> fields = util::split(line, delimiter);
    for (auto& field : fields) field = util::trim(field);
    return fields;
}

std::vector<std::string> splitRow(const std::string& line) {
    return splitRow(line, detectDelimiter(line));
}

}
}
