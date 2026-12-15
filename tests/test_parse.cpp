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

SGS_TEST(parse_quoted_field_can_contain_delimiter) {
    auto fields = parse::splitRow("\"S2301001\",\"张,伟\",88.0");
    SGS_CHECK_EQ(fields.size(), size_t(3));
    SGS_CHECK_EQ(fields[0], std::string("S2301001"));
    SGS_CHECK_EQ(fields[1], std::string("张,伟"));
    SGS_CHECK_EQ(fields[2], std::string("88.0"));

    auto piped = parse::splitRow("\"a|b\"|c");
    SGS_CHECK_EQ(piped.size(), size_t(2));
    SGS_CHECK_EQ(piped[0], std::string("a|b"));
    SGS_CHECK_EQ(piped[1], std::string("c"));
}

SGS_TEST(parse_doubled_quotes_unescape) {
    auto fields = parse::splitRow("\"a\"\"b\",c");
    SGS_CHECK_EQ(fields.size(), size_t(2));
    SGS_CHECK_EQ(fields[0], std::string("a\"b"));
    SGS_CHECK_EQ(fields[1], std::string("c"));

    // 引号字段内容本身被引号包围: """a""" -> "a"
    auto quoted = parse::splitRow("\"\"\"a\"\"\"");
    SGS_CHECK_EQ(quoted.size(), size_t(1));
    SGS_CHECK_EQ(quoted[0], std::string("\"a\""));
}

SGS_TEST(parse_quoted_empty_and_spaced_fields) {
    auto fields = parse::splitRow("\"\",\" 张伟 \",x");
    SGS_CHECK_EQ(fields.size(), size_t(3));
    SGS_CHECK_EQ(fields[0], std::string(""));
    SGS_CHECK_EQ(fields[1], std::string(" 张伟 "));  // 引号内的空白保留
    SGS_CHECK_EQ(fields[2], std::string("x"));
}

SGS_TEST(parse_delimiter_detection_ignores_quoted_delimiters) {
    // 引号内的竖线不参与分隔符统计，整行按逗号分隔
    SGS_CHECK_EQ(parse::detectDelimiter("\"a|b\",c,d"), ',');
    auto fields = parse::splitRow("\"a|b\",c,d");
    SGS_CHECK_EQ(fields.size(), size_t(3));
    SGS_CHECK_EQ(fields[0], std::string("a|b"));
    SGS_CHECK_EQ(fields[1], std::string("c"));
    SGS_CHECK_EQ(fields[2], std::string("d"));
}

SGS_TEST(parse_unterminated_quote_is_treated_as_plain_text) {
    auto fields = parse::splitRow("\"abc,d");
    SGS_CHECK_EQ(fields.size(), size_t(1));
    SGS_CHECK_EQ(fields[0], std::string("\"abc,d"));
}

SGS_TEST(parse_quoted_matrix_row) {
    auto fields = parse::splitRow(
        "\"S2301001\",\"张伟\",\"88.0\",\"92.0\"");
    SGS_CHECK_EQ(fields.size(), size_t(4));
    SGS_CHECK_EQ(fields[0], std::string("S2301001"));
    SGS_CHECK_EQ(fields[1], std::string("张伟"));
    SGS_CHECK_EQ(fields[2], std::string("88.0"));
    SGS_CHECK_EQ(fields[3], std::string("92.0"));
}

SGS_TEST(parse_join_row_plain_fields) {
    SGS_CHECK_EQ(parse::joinRow({"学号", "姓名", "语文"}),
                 std::string("学号,姓名,语文"));
    SGS_CHECK_EQ(parse::joinRow({"a", "b"}, '|'), std::string("a|b"));
    SGS_CHECK_EQ(parse::joinRow({}), std::string(""));
}

SGS_TEST(parse_join_row_quotes_special_fields) {
    std::vector<std::string> fields = {"S2301001", "张,伟", "a\"b",
                                       "x|y",      " 空格 ", ""};
    std::string line = parse::joinRow(fields, ',');
    SGS_CHECK_EQ(line,
                 std::string("S2301001,\"张,伟\",\"a\"\"b\",\"x|y\",\" 空格 \","));
    // 指定分隔符解析可原样还原
    auto parsed = parse::splitRow(line, ',');
    SGS_CHECK_EQ(parsed.size(), fields.size());
    for (size_t i = 0; i < fields.size(); ++i) {
        SGS_CHECK_EQ(parsed[i], fields[i]);
    }
    // 自动分隔符检测同样能还原（引号内的 | 不干扰逗号识别）
    auto autoParsed = parse::splitRow(line);
    SGS_CHECK_EQ(autoParsed.size(), fields.size());
    SGS_CHECK_EQ(autoParsed[3], std::string("x|y"));
}

SGS_TEST(parse_join_row_roundtrip_with_chinese_names) {
    std::vector<std::string> fields = {"S2301001", "张伟", "88.0", "92.0",
                                       "85.0",     "79.0", ""};
    std::string line = parse::joinRow(fields, ',');
    SGS_CHECK_EQ(line, std::string("S2301001,张伟,88.0,92.0,85.0,79.0,"));
    auto parsed = parse::splitRow(line);
    SGS_CHECK_EQ(parsed.size(), fields.size());
    for (size_t i = 0; i < fields.size(); ++i) {
        SGS_CHECK_EQ(parsed[i], fields[i]);
    }
}
