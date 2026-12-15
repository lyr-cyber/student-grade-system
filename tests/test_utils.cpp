#include "test_framework.h"
#include "utils.h"

using namespace sgs;

SGS_TEST(trim_removes_surrounding_whitespace) {
    SGS_CHECK_EQ(util::trim("  abc \t\r\n"), std::string("abc"));
    SGS_CHECK_EQ(util::trim("abc"), std::string("abc"));
    SGS_CHECK_EQ(util::trim("   "), std::string(""));
    SGS_CHECK_EQ(util::trim(""), std::string(""));
}

SGS_TEST(split_and_join_roundtrip) {
    auto parts = util::split("a|b||c|", '|');
    SGS_CHECK_EQ(parts.size(), size_t(5));
    SGS_CHECK_EQ(parts[0], std::string("a"));
    SGS_CHECK_EQ(parts[1], std::string("b"));
    SGS_CHECK_EQ(parts[2], std::string(""));
    SGS_CHECK_EQ(parts[3], std::string("c"));
    SGS_CHECK_EQ(parts[4], std::string(""));

    auto single = util::split("abc", '|');
    SGS_CHECK_EQ(single.size(), size_t(1));
    SGS_CHECK_EQ(single[0], std::string("abc"));

    SGS_CHECK_EQ(util::join({"a", "b", "c"}, ", "), std::string("a, b, c"));
    SGS_CHECK_EQ(util::join({}, ","), std::string(""));
}

SGS_TEST(to_lower_keeps_digits_and_punctuation) {
    SGS_CHECK_EQ(util::toLower("AbC_123-X"), std::string("abc_123-x"));
    SGS_CHECK_EQ(util::toLower(""), std::string(""));
}

SGS_TEST(try_parse_double_accepts_valid_numbers) {
    double value = 0.0;
    SGS_CHECK(util::tryParseDouble(" 92.5 ", value));
    SGS_CHECK_NEAR(value, 92.5, 1e-9);
    SGS_CHECK(util::tryParseDouble("100", value));
    SGS_CHECK_NEAR(value, 100.0, 1e-9);
    SGS_CHECK(util::tryParseDouble("-0.5", value));
    SGS_CHECK_NEAR(value, -0.5, 1e-9);
}

SGS_TEST(try_parse_double_rejects_invalid_input) {
    double value = 0.0;
    SGS_CHECK(!util::tryParseDouble("", value));
    SGS_CHECK(!util::tryParseDouble("abc", value));
    SGS_CHECK(!util::tryParseDouble("12abc", value));
    SGS_CHECK(!util::tryParseDouble("nan", value));
    SGS_CHECK(!util::tryParseDouble("inf", value));
}

SGS_TEST(try_parse_int_accepts_and_rejects) {
    int value = 0;
    SGS_CHECK(util::tryParseInt(" 42 ", value));
    SGS_CHECK_EQ(value, 42);
    SGS_CHECK(util::tryParseInt("-7", value));
    SGS_CHECK_EQ(value, -7);
    SGS_CHECK(!util::tryParseInt("12.5", value));
    SGS_CHECK(!util::tryParseInt("abc", value));
    SGS_CHECK(!util::tryParseInt("", value));
    SGS_CHECK(!util::tryParseInt("99999999999999999999", value));
}

SGS_TEST(format_double_uses_fixed_precision) {
    SGS_CHECK_EQ(util::formatDouble(3.14159, 2), std::string("3.14"));
    SGS_CHECK_EQ(util::formatDouble(60.0, 1), std::string("60.0"));
    SGS_CHECK_EQ(util::formatDouble(85.0), std::string("85.00"));
}

SGS_TEST(display_width_counts_cjk_as_two_columns) {
    SGS_CHECK_EQ(util::displayWidth("abc"), size_t(3));
    SGS_CHECK_EQ(util::displayWidth("成绩"), size_t(4));
    SGS_CHECK_EQ(util::displayWidth("A成绩B"), size_t(6));
    SGS_CHECK_EQ(util::displayWidth(""), size_t(0));
}

SGS_TEST(pad_and_truncate_respect_display_width) {
    SGS_CHECK_EQ(util::padRight("abc", 5), std::string("abc  "));
    SGS_CHECK_EQ(util::padRight("abcdef", 3), std::string("abcdef"));
    SGS_CHECK_EQ(util::padRight("成绩", 6), std::string("成绩  "));
    SGS_CHECK_EQ(util::padLeft("abc", 5), std::string("  abc"));
    SGS_CHECK_EQ(util::padLeft("成绩", 6), std::string("  成绩"));
    SGS_CHECK_EQ(util::truncateDisplay("A成绩B", 5), std::string("A成绩"));
    SGS_CHECK_EQ(util::truncateDisplay("abcdef", 3), std::string("abc"));
    // 宽字符放不下整个字符时不截断半个字符
    SGS_CHECK_EQ(util::truncateDisplay("成绩", 1), std::string(""));
    SGS_CHECK_EQ(util::truncateDisplay("成绩", 3), std::string("成"));
}

SGS_TEST(repeat_text_concatenates) {
    SGS_CHECK_EQ(util::repeatText("ab", 3), std::string("ababab"));
    SGS_CHECK_EQ(util::repeatText("x", 0), std::string(""));
}

SGS_TEST(password_hash_roundtrip) {
    std::string stored = util::makeStoredPassword("secret123");
    SGS_CHECK(stored.find('$') != std::string::npos);
    SGS_CHECK(util::verifyPassword("secret123", stored));
    SGS_CHECK(!util::verifyPassword("secret124", stored));
    SGS_CHECK(!util::verifyPassword("", stored));
}

SGS_TEST(password_hash_uses_random_salt) {
    std::string first = util::makeStoredPassword("secret123");
    std::string second = util::makeStoredPassword("secret123");
    SGS_CHECK(first != second);
    SGS_CHECK(util::verifyPassword("secret123", first));
    SGS_CHECK(util::verifyPassword("secret123", second));
}

SGS_TEST(password_hash_is_deterministic_for_same_salt) {
    SGS_CHECK_EQ(util::hashPassword("secret123", "abc123"),
                 util::hashPassword("secret123", "abc123"));
    SGS_CHECK(util::hashPassword("secret123", "abc123") !=
              util::hashPassword("secret123", "abc124"));
    SGS_CHECK(!util::hashPassword("secret123", "abc123").empty());
}

SGS_TEST(password_verify_rejects_malformed_stored_value) {
    SGS_CHECK(!util::verifyPassword("x", ""));
    SGS_CHECK(!util::verifyPassword("x", "noseparator"));
    SGS_CHECK(!util::verifyPassword("x", "salt$"));
    SGS_CHECK(!util::verifyPassword("x", "$hash"));
    SGS_CHECK(!util::verifyPassword("x", "v2$"));
    SGS_CHECK(!util::verifyPassword("x", "v2$salt"));
    SGS_CHECK(!util::verifyPassword("x", "v2$salt$"));
    SGS_CHECK(!util::verifyPassword("x", "v2$$hash"));
}

SGS_TEST(password_v2_format_and_verification) {
    std::string stored = util::makeStoredPassword("secret123");
    // 格式：v2$<16位十六进制盐>$<64位十六进制哈希>
    SGS_CHECK(stored.rfind("v2$", 0) == 0);
    SGS_CHECK(!util::isLegacyPasswordHash(stored));
    std::string rest = stored.substr(3);
    size_t pos = rest.find('$');
    SGS_CHECK(pos != std::string::npos);
    std::string salt = rest.substr(0, pos);
    std::string hash = rest.substr(pos + 1);
    SGS_CHECK_EQ(salt.size(), size_t(16));
    SGS_CHECK_EQ(hash.size(), size_t(64));
    SGS_CHECK_EQ(util::hashPasswordV2("secret123", salt), hash);
    SGS_CHECK(util::verifyPassword("secret123", stored));
    SGS_CHECK(!util::verifyPassword("secret124", stored));
}

SGS_TEST(password_hash_v2_changes_with_salt_and_password) {
    std::string a = util::hashPasswordV2("secret123", "s1");
    std::string b = util::hashPasswordV2("secret123", "s2");
    std::string c = util::hashPasswordV2("secret124", "s1");
    SGS_CHECK_EQ(a.size(), size_t(64));
    SGS_CHECK(a != b);
    SGS_CHECK(a != c);
    SGS_CHECK_EQ(a, util::hashPasswordV2("secret123", "s1"));
}

SGS_TEST(password_verify_supports_legacy_hash) {
    const std::string salt = "0123456789abcdef";
    const std::string legacy =
        salt + "$" + util::hashPassword("secret123", salt);
    SGS_CHECK(util::isLegacyPasswordHash(legacy));
    SGS_CHECK(!util::isLegacyPasswordHash("v2$" + salt + "$" +
                                          std::string(64, 'a')));
    SGS_CHECK(util::verifyPassword("secret123", legacy));
    SGS_CHECK(!util::verifyPassword("secret124", legacy));
}

SGS_TEST(account_validation) {
    SGS_CHECK(util::isValidAccount("S2301001"));
    SGS_CHECK(util::isValidAccount("T_01"));
    SGS_CHECK(!util::isValidAccount("ab"));
    SGS_CHECK(!util::isValidAccount("S2301001!"));
    SGS_CHECK(!util::isValidAccount(""));
    SGS_CHECK(!util::isValidAccount("a b c"));
    SGS_CHECK(!util::isValidAccount(std::string(21, 'a')));
}

SGS_TEST(phone_validation) {
    SGS_CHECK(util::isValidPhone("13800138000"));
    SGS_CHECK(util::isValidPhone("+86 138-0013-8000"));
    SGS_CHECK(util::isValidPhone(""));
    SGS_CHECK(!util::isValidPhone("123"));
    SGS_CHECK(!util::isValidPhone("1380013800a"));
}

SGS_TEST(name_validation) {
    SGS_CHECK(util::isValidName("张伟"));
    SGS_CHECK(util::isValidName("Alice"));
    SGS_CHECK(!util::isValidName(""));
    SGS_CHECK(!util::isValidName("张|伟"));
    SGS_CHECK(!util::isValidName(std::string(61, 'a')));
    SGS_CHECK(!util::isValidName("line1\nline2"));
}

SGS_TEST(password_policy_validation) {
    SGS_CHECK(util::isValidPassword("123456"));
    SGS_CHECK(util::isValidPassword(std::string(32, 'a')));
    SGS_CHECK(!util::isValidPassword("12345"));
    SGS_CHECK(!util::isValidPassword(std::string(33, 'a')));
    SGS_CHECK(!util::isValidPassword("123 456"));
    SGS_CHECK(!util::isValidPassword(""));
}

SGS_TEST(role_helpers_and_default_passwords) {
    SGS_CHECK(roleFromToken(roleToken(Role::Student)) == Role::Student);
    SGS_CHECK(roleFromToken(roleToken(Role::Teacher)) == Role::Teacher);
    SGS_CHECK(roleFromToken(roleToken(Role::Admin)) == Role::Admin);
    SGS_CHECK(roleFromToken("nobody") == Role::Unknown);
    SGS_CHECK_EQ(roleName(Role::Student), std::string("学生"));
    SGS_CHECK_EQ(roleName(Role::Unknown), std::string("未知"));
    SGS_CHECK_EQ(util::defaultPasswordFor(Role::Student), std::string("123456"));
    SGS_CHECK_EQ(util::defaultPasswordFor(Role::Teacher),
                 std::string("teacher123"));
    SGS_CHECK_EQ(util::defaultPasswordFor(Role::Admin), std::string("admin123"));
}
