#pragma once

// 零依赖的极简单元测试框架：
//   SGS_TEST(name) { ... }               定义一个测试用例
//   SGS_CHECK(cond)                      断言表达式为真
//   SGS_CHECK_EQ(actual, expected)       断言两者相等，失败时打印实际值与期望值
//   SGS_CHECK_NEAR(actual, expected, eps) 断言浮点数误差不超过 eps
//   SGS_CHECK_THROWS(expr, ExceptionType) 断言表达式抛出指定异常
// 用例通过静态注册器自动收集，无需手动维护用例列表。

#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace sgstest {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

inline int& failureCount() {
    static int count = 0;
    return count;
}

inline int& checkCount() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> body) {
        registry().push_back({name, std::move(body)});
    }
};

inline void reportFailure(const char* file, int line,
                          const std::string& message) {
    ++failureCount();
    std::cerr << "    FAIL " << file << ":" << line << "  " << message << '\n';
}

inline int runAllTests() {
    int failedCases = 0;
    for (const auto& tc : registry()) {
        int failuresBefore = failureCount();
        try {
            tc.body();
        } catch (const std::exception& e) {
            reportFailure(__FILE__, __LINE__,
                          std::string("未捕获异常: ") + e.what());
        } catch (...) {
            reportFailure(__FILE__, __LINE__, "未捕获未知异常");
        }
        bool passed = failureCount() == failuresBefore;
        std::cout << (passed ? "[ PASS ] " : "[ FAIL ] ") << tc.name << '\n';
        if (!passed) ++failedCases;
    }
    std::cout << "\n共运行 " << registry().size() << " 个用例，"
              << checkCount() << " 条断言，"
              << failedCases << " 个用例失败。\n";
    return failedCases == 0 ? 0 : 1;
}

}  // namespace sgstest

#define SGS_TEST(name)                                                       \
    static void sgs_test_##name();                                           \
    static ::sgstest::Registrar sgs_registrar_##name(#name,                  \
                                                     sgs_test_##name);       \
    static void sgs_test_##name()

#define SGS_CHECK(cond)                                                      \
    do {                                                                     \
        ++::sgstest::checkCount();                                           \
        if (!(cond)) {                                                       \
            ::sgstest::reportFailure(__FILE__, __LINE__,                     \
                                     "CHECK 失败: " #cond);                  \
        }                                                                    \
    } while (0)

#define SGS_CHECK_EQ(actual, expected)                                       \
    do {                                                                     \
        ++::sgstest::checkCount();                                           \
        const auto& sgsActual = (actual);                                    \
        const auto& sgsExpected = (expected);                                \
        if (!(sgsActual == sgsExpected)) {                                   \
            std::ostringstream sgsOss;                                       \
            sgsOss << "CHECK_EQ 失败: " #actual " == " #expected             \
                   << "  (实际: " << sgsActual                               \
                   << ", 期望: " << sgsExpected << ")";                      \
            ::sgstest::reportFailure(__FILE__, __LINE__, sgsOss.str());      \
        }                                                                    \
    } while (0)

#define SGS_CHECK_NEAR(actual, expected, eps)                                \
    do {                                                                     \
        ++::sgstest::checkCount();                                           \
        double sgsActual = static_cast<double>(actual);                      \
        double sgsExpected = static_cast<double>(expected);                  \
        if (!(std::fabs(sgsActual - sgsExpected)                         \
              <= static_cast<double>(eps))) {                                \
            std::ostringstream sgsOss;                                       \
            sgsOss << "CHECK_NEAR 失败: " #actual " ≈ " #expected            \
                   << "  (实际: " << sgsActual                               \
                   << ", 期望: " << sgsExpected                              \
                   << ", 误差上限: " << (eps) << ")";                        \
            ::sgstest::reportFailure(__FILE__, __LINE__, sgsOss.str());      \
        }                                                                    \
    } while (0)

#define SGS_CHECK_THROWS(expression, ExceptionType)                          \
    do {                                                                     \
        ++::sgstest::checkCount();                                           \
        bool sgsThrown = false;                                              \
        try {                                                                \
            (void)(expression);                                              \
        } catch (const ExceptionType&) {                                     \
            sgsThrown = true;                                                \
        } catch (...) {                                                      \
        }                                                                    \
        if (!sgsThrown) {                                                    \
            ::sgstest::reportFailure(                                        \
                __FILE__, __LINE__,                                          \
                "CHECK_THROWS 失败: " #expression " 未抛出 " #ExceptionType); \
        }                                                                    \
    } while (0)
