#include "parse.h"
#include "test_framework.h"

using namespace sgs;

SGS_TEST(parse_detects_delimiter_priority) {
    SGS_CHECK_EQ(parse::detectDelimiter("学号|姓名|语文"), '|');
    SGS_CHECK_EQ(parse::detectDelimiter("学号,姓名,语文"), ',');
    SGS_CHECK_EQ(parse::detectDelimiter("学号\t姓名\t语文"), '\t');
    // 制表符优先于竖线（与旧版导入解析行为一致）
    SGS_CHECK_EQ(parse::detectDelimiter("学号|姓名\t语文"), '\t');
    SGS_CHECK_EQ(parse::detectDelimiter("没有分隔符"), ',');
}

SGS_TEST(parse_splits_row_by_detected_delimiter) {
    auto fields = parse::splitRow("S2301001 | 张伟 | 88.0");
    SGS_CHECK_EQ(fields.size(), size_t(3));
    SGS_CHECK_EQ(fields[0], std::string("S2301001"));
    SGS_CHECK_EQ(fields[1], std::string("张伟"));
    SGS_CHECK_EQ(fields[2], std::string("88.0"));
}

SGS_TEST(parse_splits_rows_with_other_delimiters) {
    auto comma = parse::splitRow("S2301001,张伟,88.0");
    SGS_CHECK_EQ(comma.size(), size_t(3));
    SGS_CHECK_EQ(comma[1], std::string("张伟"));

    auto tab = parse::splitRow("S2301001\t张伟\t88.0");
    SGS_CHECK_EQ(tab.size(), size_t(3));
    SGS_CHECK_EQ(tab[0], std::string("S2301001"));
    SGS_CHECK_EQ(tab[2], std::string("88.0"));
}

SGS_TEST(parse_keeps_empty_fields) {
    auto fields = parse::splitRow("S2301001|张伟|||90");
    SGS_CHECK_EQ(fields.size(), size_t(5));
    SGS_CHECK_EQ(fields[2], std::string(""));
    SGS_CHECK_EQ(fields[3], std::string(""));
    SGS_CHECK_EQ(fields[4], std::string("90"));
}

SGS_TEST(parse_handles_explicit_delimiter_and_trims_fields) {
    auto fields = parse::splitRow("  a , b , c  ", ',');
    SGS_CHECK_EQ(fields.size(), size_t(3));
    SGS_CHECK_EQ(fields[0], std::string("a"));
    SGS_CHECK_EQ(fields[1], std::string("b"));
    SGS_CHECK_EQ(fields[2], std::string("c"));
}
