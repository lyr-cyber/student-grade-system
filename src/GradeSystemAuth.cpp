#include "GradeSystem.h"

#include "utils.h"

namespace sgs {

const User* GradeSystem::findAnyUser(const std::string& account) const {
    for (const auto& student : students_) {
        if (student.account() == account) return &student;
    }
    for (const auto& teacher : teachers_) {
        if (teacher.account() == account) return &teacher;
    }
    for (const auto& admin : admins_) {
        if (admin.account() == account) return &admin;
    }
    return nullptr;
}

void GradeSystem::requireLoggedIn() const {
    if (sessionAccount_.empty()) {
        throw PermissionException("请先登录");
    }
}

const Admin& GradeSystem::requireAdmin() const {
    requireLoggedIn();
    if (sessionRole_ != Role::Admin) {
        throw PermissionException("仅超级管理员可执行此操作");
    }
    const Admin* admin = findAdmin(sessionAccount_);
    if (admin == nullptr) {
        throw PermissionException("登录状态无效，请重新登录");
    }
    return *admin;
}

const Teacher& GradeSystem::requireTeacher() const {
    requireLoggedIn();
    if (sessionRole_ != Role::Teacher) {
        throw PermissionException("仅教师可执行此操作");
    }
    const Teacher* teacher = findTeacher(sessionAccount_);
    if (teacher == nullptr) {
        throw PermissionException("登录状态无效，请重新登录");
    }
    return *teacher;
}

const Student& GradeSystem::requireStudent() const {
    requireLoggedIn();
    if (sessionRole_ != Role::Student) {
        throw PermissionException("仅学生可执行此操作");
    }
    const Student* student = findStudent(sessionAccount_);
    if (student == nullptr) {
        throw PermissionException("登录状态无效，请重新登录");
    }
    return *student;
}

bool GradeSystem::isLoggedIn() const {
    return !sessionAccount_.empty() &&
           findAnyUser(sessionAccount_) != nullptr;
}

const User* GradeSystem::currentUser() const {
    if (sessionAccount_.empty()) return nullptr;
    return findAnyUser(sessionAccount_);
}

const User* GradeSystem::login(const std::string& account,
                               const std::string& password) {
    if (!sessionAccount_.empty()) logout();

    std::string acc = util::trim(account);
    const User* user = findAnyUser(acc);
    Role role = (user != nullptr) ? user->role() : Role::Unknown;

    auto fail = [&](const std::string& message) -> const User* {
        recordLoginAttempt(acc, role, false);
        operationLog_.append(acc, role, "登录失败", message);
        throw AuthException(message);
    };

    if (user == nullptr) return fail("账号或密码错误");
    if (!user->active()) return fail("账号已被禁用，请联系超级管理员");
    if (!util::verifyPassword(password, user->passwordHash())) {
        return fail("账号或密码错误");
    }

    // 旧版密码哈希（FNV-1a）在登录成功后透明升级为新版 v2（SHA-256 迭代），
    // 用户无需任何额外操作。
    if (util::isLegacyPasswordHash(user->passwordHash())) {
        std::string upgraded = util::makeStoredPassword(password);
        bool changed = false;
        for (auto& student : students_) {
            if (&student == user) {
                student.setPasswordHash(upgraded);
                changed = true;
            }
        }
        for (auto& teacher : teachers_) {
            if (&teacher == user) {
                teacher.setPasswordHash(upgraded);
                changed = true;
            }
        }
        for (auto& admin : admins_) {
            if (&admin == user) {
                admin.setPasswordHash(upgraded);
                changed = true;
            }
        }
        if (changed) {
            try {
                saveUsers();
            } catch (...) {
                // 保存失败不影响本次登录，内存中的新哈希会在下次保存时落盘
            }
            user = findAnyUser(acc);
            operationLog_.append(acc, role, "密码哈希升级",
                                 "旧版哈希已升级为 v2（SHA-256 迭代）");
        }
    }

    sessionAccount_ = user->account();
    sessionRole_ = user->role();
    recordLoginAttempt(acc, role, true);
    operationLog_.append(acc, role, "登录", "登录成功");
    return user;
}

void GradeSystem::recordLoginAttempt(const std::string& account, Role role,
                                     bool success) {
    LoginRecord record;
    record.time = util::nowTimestamp();
    record.account = account;
    record.role = role;
    record.success = success;
    loginRecords_.push_back(record);
    try {
        saveLoginRecords();
    } catch (...) {
    }
}

void GradeSystem::logout() {
    if (sessionAccount_.empty()) return;
    operationLog_.append(sessionAccount_, sessionRole_, "退出登录", "");
    sessionAccount_.clear();
    sessionRole_ = Role::Unknown;
}

void GradeSystem::logAction(const std::string& action,
                            const std::string& detail) {
    if (sessionAccount_.empty()) {
        operationLog_.append("system", Role::Unknown, action, detail);
        return;
    }
    operationLog_.append(sessionAccount_, sessionRole_, action, detail);
}

void GradeSystem::changeOwnPassword(const std::string& oldPassword,
                                    const std::string& newPassword) {
    requireLoggedIn();
    if (!util::isValidPassword(newPassword)) {
        throw ValidationException("新密码长度需为 6-32 位，且不能包含空白字符");
    }
    if (oldPassword == newPassword) {
        throw ValidationException("新密码不能与原密码相同");
    }
    const User* user = currentUser();
    if (user == nullptr) {
        throw PermissionException("登录状态无效，请重新登录");
    }
    if (!util::verifyPassword(oldPassword, user->passwordHash())) {
        throw AuthException("原密码不正确");
    }

    std::string stored = util::makeStoredPassword(newPassword);
    bool updated = false;
    for (auto& student : students_) {
        if (student.account() == sessionAccount_) {
            student.setPasswordHash(stored);
            updated = true;
        }
    }
    for (auto& teacher : teachers_) {
        if (teacher.account() == sessionAccount_) {
            teacher.setPasswordHash(stored);
            updated = true;
        }
    }
    for (auto& admin : admins_) {
        if (admin.account() == sessionAccount_) {
            admin.setPasswordHash(stored);
            updated = true;
        }
    }
    if (!updated) throw AppException("修改密码失败：账号不存在");
    saveUsers();
    logAction("修改密码", "本人修改登录密码");
}

void GradeSystem::adminResetPassword(const std::string& account,
                                     const std::string& newPassword) {
    requireAdmin();
    if (!util::isValidPassword(newPassword)) {
        throw ValidationException("新密码长度需为 6-32 位，且不能包含空白字符");
    }
    const User* target = findAnyUser(account);
    if (target == nullptr) {
        throw ValidationException("账号不存在：" + account);
    }
    if (target->role() == Role::Admin) {
        throw ValidationException("管理员账号请使用“修改密码”功能自行修改");
    }
    std::string stored = util::makeStoredPassword(newPassword);
    for (auto& student : students_) {
        if (student.account() == account) {
            student.setPasswordHash(stored);
            saveUsers();
            logAction("重置密码", "重置账号 " + account + " 的登录密码");
            return;
        }
    }
    for (auto& teacher : teachers_) {
        if (teacher.account() == account) {
            teacher.setPasswordHash(stored);
            saveUsers();
            logAction("重置密码", "重置账号 " + account + " 的登录密码");
            return;
        }
    }
    throw AppException("重置密码失败：账号不存在");
}

void GradeSystem::resetAllPasswords() {
    requireAdmin();
    int studentCount = static_cast<int>(students_.size());
    int teacherCount = static_cast<int>(teachers_.size());
    for (auto& student : students_) {
        student.setPasswordHash(util::makeStoredPassword("123456"));
    }
    for (auto& teacher : teachers_) {
        teacher.setPasswordHash(util::makeStoredPassword("teacher123"));
    }
    saveUsers();
    logAction("批量重置密码",
              "重置 " + std::to_string(studentCount) + " 个学生账号（默认密码 "
                  "123456）和 " + std::to_string(teacherCount) +
                  " 个教师账号（默认密码 teacher123）");
}

}
