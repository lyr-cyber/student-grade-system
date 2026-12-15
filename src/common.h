#pragma once

#include <exception>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sgs {

using GradeKey = std::pair<std::string, std::string>;
using GradeMap = std::map<GradeKey, double>;

constexpr double kMinScore = 0.0;
constexpr double kMaxScore = 100.0;
constexpr double kPassScore = 60.0;
constexpr double kExcellentScore = 90.0;  // 优秀分数线

enum class Role { Student, Teacher, Admin, Unknown };

inline std::string roleName(Role role) {
    switch (role) {
        case Role::Student: return "学生";
        case Role::Teacher: return "教师";
        case Role::Admin:   return "超级管理员";
        default:            return "未知";
    }
}

inline std::string roleToken(Role role) {
    switch (role) {
        case Role::Student: return "student";
        case Role::Teacher: return "teacher";
        case Role::Admin:   return "admin";
        default:            return "unknown";
    }
}

inline Role roleFromToken(const std::string& token) {
    if (token == "student") return Role::Student;
    if (token == "teacher") return Role::Teacher;
    if (token == "admin")   return Role::Admin;
    return Role::Unknown;
}

class AppException : public std::runtime_error {
public:
    explicit AppException(const std::string& msg) : std::runtime_error(msg) {}
};

class AuthException : public AppException {
public:
    explicit AuthException(const std::string& msg) : AppException(msg) {}
};

class PermissionException : public AppException {
public:
    explicit PermissionException(const std::string& msg)
        : AppException("权限不足：" + msg) {}
};

class ValidationException : public AppException {
public:
    explicit ValidationException(const std::string& msg)
        : AppException("输入有误：" + msg) {}
};

class InputClosed : public std::exception {
public:
    const char* what() const noexcept override { return "input closed"; }
};

}
