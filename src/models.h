#pragma once

#include "common.h"

namespace sgs {

class User {
public:
    User() = default;
    User(std::string account, std::string passwordHash, std::string name,
         bool active = true)
        : account_(std::move(account)),
          passwordHash_(std::move(passwordHash)),
          name_(std::move(name)),
          active_(active) {}

    virtual ~User() = default;

    const std::string& account() const { return account_; }
    const std::string& name() const { return name_; }
    const std::string& passwordHash() const { return passwordHash_; }
    bool active() const { return active_; }

    void setName(const std::string& name) { name_ = name; }
    // 仅由业务层在级联修改学号（登录账号）时调用，调用前需完成唯一性校验
    void setAccount(const std::string& account) { account_ = account; }
    void setPasswordHash(const std::string& hash) { passwordHash_ = hash; }
    void setActive(bool active) { active_ = active; }

    virtual Role role() const = 0;
    std::string roleDisplay() const { return roleName(role()); }
    virtual std::string identity() const = 0;

protected:
    std::string account_;
    std::string passwordHash_;
    std::string name_;
    bool active_ = true;
};

class Student : public User {
public:
    Student() = default;
    Student(std::string studentNo, std::string passwordHash, std::string name,
            std::string gender, std::string gradeName, std::string className,
            std::string phone, bool active = true)
        : User(std::move(studentNo), std::move(passwordHash), std::move(name),
               active),
          gender_(std::move(gender)),
          gradeName_(std::move(gradeName)),
          className_(std::move(className)),
          phone_(std::move(phone)) {}

    Role role() const override { return Role::Student; }
    std::string identity() const override {
        return "学生 " + account_ + "（" + name_ + "，班级 " + className_ + "）";
    }

    const std::string& studentNo() const { return account_; }
    const std::string& gender() const { return gender_; }
    const std::string& gradeName() const { return gradeName_; }
    const std::string& className() const { return className_; }
    const std::string& phone() const { return phone_; }

    void setGender(const std::string& gender) { gender_ = gender; }
    void setGradeName(const std::string& gradeName) { gradeName_ = gradeName; }
    void setClassName(const std::string& className) { className_ = className; }
    void setPhone(const std::string& phone) { phone_ = phone; }

private:
    std::string gender_;
    std::string gradeName_;
    std::string className_;
    std::string phone_;
};

class Teacher : public User {
public:
    Teacher() = default;
    Teacher(std::string teacherNo, std::string passwordHash, std::string name,
            std::string managedClass, std::string phone, bool active = true)
        : User(std::move(teacherNo), std::move(passwordHash), std::move(name),
               active),
          managedClass_(std::move(managedClass)),
          phone_(std::move(phone)) {}

    Role role() const override { return Role::Teacher; }
    std::string identity() const override {
        return "教师 " + account_ + "（" + name_ + "，管理班级 " +
               managedClass_ + "）";
    }

    const std::string& teacherNo() const { return account_; }
    const std::string& managedClass() const { return managedClass_; }
    const std::string& phone() const { return phone_; }

    void setManagedClass(const std::string& className) {
        managedClass_ = className;
    }
    void setPhone(const std::string& phone) { phone_ = phone; }

private:
    std::string managedClass_;
    std::string phone_;
};

class Admin : public User {
public:
    Admin() = default;
    Admin(std::string account, std::string passwordHash, std::string name,
          bool active = true)
        : User(std::move(account), std::move(passwordHash), std::move(name),
               active) {}

    Role role() const override { return Role::Admin; }
    std::string identity() const override {
        return "超级管理员 " + account_ + "（" + name_ + "）";
    }
};

struct Subject {
    std::string name;
    double credit = 1.0;

    Subject() = default;
    Subject(std::string n, double c) : name(std::move(n)), credit(c) {}
};

struct LoginRecord {
    std::string time;
    std::string account;
    Role role = Role::Unknown;
    bool success = false;

    std::string resultText() const { return success ? "成功" : "失败"; }
};

struct ImportResult {
    std::string file;
    int totalRows = 0;
    int validRows = 0;
    int appliedRows = 0;
    int skippedRows = 0;
    bool applied = false;
    std::vector<std::string> errors;
};

// 批量导入用的原始账号信息（尚未校验与哈希）
struct StudentRegistration {
    std::string studentNo;
    std::string name;
    std::string gender;
    std::string gradeName;
    std::string className;
    std::string phone;
    std::string password;
};

struct TeacherRegistration {
    std::string teacherNo;
    std::string name;
    std::string managedClass;
    std::string phone;
    std::string password;
};

}
