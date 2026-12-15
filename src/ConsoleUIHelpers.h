#pragma once

// ConsoleUI 各实现文件共用的小工具函数（仅在界面层内部使用）。
// 以 inline 定义放在头文件中，避免拆分后的多个 .cpp 各自重复实现。

#include "ConsoleUI.h"

#include "utils.h"

namespace sgs {
namespace ui {

inline std::string yesNoStatus(bool active) {
    return active ? "正常" : "已禁用";
}

inline std::string displayPhone(const std::string& phone) {
    return phone.empty() ? "—" : phone;
}

inline std::string normalizeGender(const std::string& value) {
    if (value == "1" || value == "男") return "男";
    if (value == "2" || value == "女") return "女";
    if (value == "3" || value == "其他") return "其他";
    return value;
}

inline std::string rankOrDash(int rank) {
    return rank > 0 ? std::to_string(rank) : "—";
}

inline std::optional<double> promptScore(const std::string& prompt) {
    while (true) {
        std::string text = util::readLine(prompt, true);
        if (text.empty()) return std::nullopt;
        double score = 0.0;
        if (!util::tryParseDouble(text, score) || score < kMinScore ||
            score > kMaxScore) {
            util::showWarning("成绩必须在 0-100 之间，请重新输入。");
            continue;
        }
        return score;
    }
}

inline std::vector<Student> filterStudents(
    const std::vector<Student>& students, const std::string& keyword) {
    std::string key = util::toLower(util::trim(keyword));
    if (key.empty()) return students;
    std::vector<Student> result;
    for (const auto& student : students) {
        std::string haystack = util::toLower(
            student.studentNo() + " " + student.name() + " " +
            student.className() + " " + student.phone() + " " +
            student.gender() + " " + student.gradeName());
        if (haystack.find(key) != std::string::npos) {
            result.push_back(student);
        }
    }
    return result;
}

}
}
