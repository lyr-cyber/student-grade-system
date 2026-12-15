#include "GradeSystem.h"

#include "parse.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>

namespace sgs {

namespace {

std::string joinPath(const std::string& a, const std::string& b) {
    if (a.empty() || a == ".") return b;
    if (a.back() == '/' || a.back() == '\\') return a + b;
    return a + "/" + b;
}

std::string sanitizeField(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c == '|' || c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    return out;
}

std::string boolField(bool value) { return value ? "1" : "0"; }

bool parseBoolField(const std::string& value) {
    return value == "1" || value == "true" || value == "TRUE";
}

bool isGenderValue(const std::string& gender) {
    return gender == "男" || gender == "女" || gender == "其他";
}

bool isNameHeader(const std::string& text) {
    std::string t = util::toLower(util::trim(text));
    return t == "姓名" || t == "name" || t == "学生姓名";
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() &&
           text.compare(0, prefix.size(), prefix) == 0;
}

std::string describeClass(const std::string& className) {
    return className.empty() ? "（未分配）" : className;
}

}

GradeSystem::GradeSystem(std::string baseDir) : baseDir_(std::move(baseDir)) {
    if (baseDir_.empty()) baseDir_ = ".";
    dataDir_ = joinPath(baseDir_, "data");
    exportDir_ = joinPath(baseDir_, "exports");
    reportDir_ = joinPath(baseDir_, "reports");
    importDir_ = joinPath(baseDir_, "import");
    backupDir_ = dataDir_ + "/backups";
}

void GradeSystem::initialize() {
    auto ensure = [](const std::string& path) {
        if (!storage::ensureDir(path)) {
            throw AppException("无法创建目录：" + path);
        }
    };
    ensure(dataDir_);
    ensure(backupDir_);
    ensure(exportDir_);
    ensure(reportDir_);
    ensure(importDir_);

    operationLog_.setPath(logFilePath());
    operationLog_.load();

    bool fresh = !storage::fileExists(dataDir_ + "/users.txt");
    if (fresh) {
        seedDemo();
        saveAll();
        operationLog_.append("system", Role::Admin, "系统初始化",
                             "首次运行，已生成演示数据（默认账号见 README）");
    } else {
        loadAll();
    }
    createSampleImportFile();
}

void GradeSystem::shutdown() {
    saveAll();
}

void GradeSystem::loadAll() {
    loadUsers();
    loadSubjects();
    loadGrades();
    loadLoginRecords();
}

void GradeSystem::loadUsers() {
    students_.clear();
    teachers_.clear();
    admins_.clear();

    const std::string path = dataDir_ + "/users.txt";
    std::vector<std::string> lines = storage::readLines(path);
    std::set<std::string> accounts;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        if (util::trim(line).empty()) continue;
        std::vector<std::string> fields = util::split(line, '|');
        const std::string where =
            "用户数据格式错误（第 " + std::to_string(i + 1) + " 行）";
        if (fields.size() < 5) throw AppException(where);
        const std::string& type = fields[0];
        const std::string& account = fields[1];
        if (account.empty() || accounts.count(account)) {
            throw AppException("用户账号为空或重复：" + account);
        }
        bool active = parseBoolField(fields[3]);

        if (type == "STUDENT" && fields.size() == 9) {
            students_.emplace_back(account, fields[2], fields[4], fields[5],
                                   fields[6], fields[7], fields[8], active);
        } else if (type == "TEACHER" && fields.size() == 7) {
            teachers_.emplace_back(account, fields[2], fields[4], fields[5],
                                   fields[6], active);
        } else if (type == "ADMIN" && fields.size() == 5) {
            admins_.emplace_back(account, fields[2], fields[4], active);
        } else {
            throw AppException(where);
        }
        accounts.insert(account);
    }
    if (admins_.empty()) {
        throw AppException("用户数据中缺少超级管理员账号");
    }
}

void GradeSystem::loadSubjects() {
    subjects_.clear();
    const std::string path = dataDir_ + "/subjects.txt";
    if (!storage::fileExists(path)) return;
    std::vector<std::string> lines = storage::readLines(path);
    std::set<std::string> names;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (util::trim(lines[i]).empty()) continue;
        std::vector<std::string> fields = util::split(lines[i], '|');
        if (fields.empty() || util::trim(fields[0]).empty()) {
            throw AppException("科目数据格式错误（第 " +
                               std::to_string(i + 1) + " 行）");
        }
        std::string name = util::trim(fields[0]);
        if (names.count(name)) {
            throw AppException("科目重复：" + name);
        }
        double credit = 1.0;
        if (fields.size() >= 2 && !util::trim(fields[1]).empty()) {
            if (!util::tryParseDouble(fields[1], credit) || credit <= 0) {
                throw AppException("科目学分非法（第 " +
                                   std::to_string(i + 1) + " 行）");
            }
        }
        subjects_.emplace_back(name, credit);
        names.insert(name);
    }
}

void GradeSystem::loadGrades() {
    grades_.clear();
    const std::string path = dataDir_ + "/grades.txt";
    if (!storage::fileExists(path)) return;
    std::vector<std::string> lines = storage::readLines(path);
    for (size_t i = 0; i < lines.size(); ++i) {
        if (util::trim(lines[i]).empty()) continue;
        std::vector<std::string> fields = util::split(lines[i], '|');
        if (fields.size() != 3) {
            throw AppException("成绩数据格式错误（第 " +
                               std::to_string(i + 1) + " 行）");
        }
        std::string studentNo = util::trim(fields[0]);
        std::string subject = util::trim(fields[1]);
        double score = 0.0;
        if (findStudent(studentNo) == nullptr) {
            throw AppException("成绩数据引用了不存在的学号：" + studentNo);
        }
        if (findSubject(subject) == nullptr) {
            throw AppException("成绩数据引用了不存在的科目：" + subject);
        }
        if (!util::tryParseDouble(fields[2], score) || score < kMinScore ||
            score > kMaxScore) {
            throw AppException("成绩数据非法（第 " +
                               std::to_string(i + 1) + " 行）");
        }
        grades_[{studentNo, subject}] = score;
    }
}

void GradeSystem::loadLoginRecords() {
    loginRecords_.clear();
    const std::string path = dataDir_ + "/login_records.txt";
    if (!storage::fileExists(path)) return;
    std::vector<std::string> lines = storage::readLines(path);
    for (const auto& line : lines) {
        if (util::trim(line).empty()) continue;
        std::vector<std::string> fields = util::split(line, '|');
        if (fields.size() != 4) continue;
        LoginRecord record;
        record.time = fields[0];
        record.account = fields[1];
        record.role = roleFromToken(fields[2]);
        record.success = parseBoolField(fields[3]);
        loginRecords_.push_back(std::move(record));
    }
}

void GradeSystem::saveAll() {
    saveUsers();
    saveSubjects();
    saveGrades();
    saveLoginRecords();
    operationLog_.save();
}

void GradeSystem::saveUsers() const {
    std::vector<std::string> lines;
    for (const auto& student : students_) {
        lines.push_back("STUDENT|" + sanitizeField(student.account()) + "|" +
                        sanitizeField(student.passwordHash()) + "|" +
                        boolField(student.active()) + "|" +
                        sanitizeField(student.name()) + "|" +
                        sanitizeField(student.gender()) + "|" +
                        sanitizeField(student.gradeName()) + "|" +
                        sanitizeField(student.className()) + "|" +
                        sanitizeField(student.phone()));
    }
    for (const auto& teacher : teachers_) {
        lines.push_back("TEACHER|" + sanitizeField(teacher.account()) + "|" +
                        sanitizeField(teacher.passwordHash()) + "|" +
                        boolField(teacher.active()) + "|" +
                        sanitizeField(teacher.name()) + "|" +
                        sanitizeField(teacher.managedClass()) + "|" +
                        sanitizeField(teacher.phone()));
    }
    for (const auto& admin : admins_) {
        lines.push_back("ADMIN|" + sanitizeField(admin.account()) + "|" +
                        sanitizeField(admin.passwordHash()) + "|" +
                        boolField(admin.active()) + "|" +
                        sanitizeField(admin.name()));
    }
    if (!storage::writeLines(dataDir_ + "/users.txt", lines)) {
        throw AppException("保存用户数据失败");
    }
}

void GradeSystem::saveSubjects() const {
    std::vector<std::string> lines;
    for (const auto& subject : subjects_) {
        lines.push_back(sanitizeField(subject.name) + "|" +
                        util::formatDouble(subject.credit, 1));
    }
    if (!storage::writeLines(dataDir_ + "/subjects.txt", lines)) {
        throw AppException("保存科目数据失败");
    }
}

void GradeSystem::saveGrades() const {
    std::vector<std::string> lines;
    for (const auto& item : grades_) {
        lines.push_back(sanitizeField(item.first.first) + "|" +
                        sanitizeField(item.first.second) + "|" +
                        util::formatDouble(item.second, 1));
    }
    if (!storage::writeLines(dataDir_ + "/grades.txt", lines)) {
        throw AppException("保存成绩数据失败");
    }
}

void GradeSystem::saveLoginRecords() const {
    std::vector<std::string> lines;
    for (const auto& record : loginRecords_) {
        lines.push_back(sanitizeField(record.time) + "|" +
                        sanitizeField(record.account) + "|" +
                        roleToken(record.role) + "|" +
                        boolField(record.success));
    }
    if (!storage::writeLines(dataDir_ + "/login_records.txt", lines)) {
        throw AppException("保存登录记录失败");
    }
}

void GradeSystem::seedDemo() {
    subjects_ = {
        {"语文", 1.0}, {"数学", 1.5}, {"英语", 1.5},
        {"物理", 1.0}, {"化学", 1.0},
    };

    admins_.clear();
    teachers_.clear();
    students_.clear();
    grades_.clear();
    loginRecords_.clear();

    admins_.emplace_back("admin", util::makeStoredPassword("admin123"),
                         "系统管理员");
    teachers_.emplace_back("T001", util::makeStoredPassword("teacher123"),
                           "王建国", "计算机2301", "13800000001");
    teachers_.emplace_back("T002", util::makeStoredPassword("teacher123"),
                           "李梅", "计算机2302", "13800000002");

    struct DemoStudent {
        const char* no;
        const char* name;
        const char* gender;
        const char* className;
        const char* phone;
        double scores[5];
    };
    const DemoStudent demos[] = {
        {"S2301001", "张伟", "男", "计算机2301", "13900000001",
         {88, 92, 85, 79, 90}},
        {"S2301002", "王芳", "女", "计算机2301", "13900000002",
         {95, 88, 91, 93, 89}},
        {"S2301003", "李强", "男", "计算机2301", "13900000003",
         {72, 65, 78, 70, 68}},
        {"S2301004", "刘洋", "男", "计算机2301", "13900000004",
         {58, 62, 55, 60, 66}},
        {"S2301005", "陈静", "女", "计算机2301", "13900000005",
         {84, 79, 90, 88, 92}},
        {"S2301006", "杨帆", "男", "计算机2301", "13900000006",
         {76, 80, 72, 75, 81}},
        {"S2302001", "赵敏", "女", "计算机2302", "13900000011",
         {91, 94, 88, 86, 90}},
        {"S2302002", "孙浩然", "男", "计算机2302", "13900000012",
         {68, 72, 75, 61, 70}},
        {"S2302003", "周婷", "女", "计算机2302", "13900000013",
         {85, 81, 87, 84, 79}},
        {"S2302004", "吴磊", "男", "计算机2302", "13900000014",
         {53, 48, 61, 57, 64}},
    };

    for (const auto& demo : demos) {
        students_.emplace_back(demo.no, util::makeStoredPassword("123456"),
                               demo.name, demo.gender, "2023级",
                               demo.className, demo.phone);
        for (size_t i = 0; i < subjects_.size(); ++i) {
            grades_[{demo.no, subjects_[i].name}] = demo.scores[i];
        }
    }
}

void GradeSystem::createSampleImportFile() {
    const std::string path = importDir_ + "/sample_grades.txt";
    if (storage::fileExists(path)) return;
    if (students_.empty() || subjects_.empty()) return;

    std::string className = students_.front().className();
    std::vector<const Student*> sampleStudents;
    for (const auto& student : students_) {
        if (student.className() != className) continue;
        sampleStudents.push_back(&student);
        if (sampleStudents.size() >= 3) break;
    }
    if (sampleStudents.empty()) return;

    std::ostringstream content;
    content << "# 批量成绩导入示例（矩阵格式，分隔符可使用 | , 或制表符）\n";
    content << "# 第 1 列为学号，第 2 列为姓名，其后每列为一个科目；空单元格表示不录入该科成绩。\n";
    content << "# 也支持明细格式，每行一条：学号|科目|成绩\n";
    content << "# 字段可用英文双引号包裹，引号内可包含分隔符，连续两个引号 \"\" 表示一个引号。\n";
    content << "# 注意：导入会覆盖同一学生同一科目的已有成绩，请在导入前确认。\n";
    content << "学号|姓名";
    for (const auto& subject : subjects_) {
        content << "|" << subject.name;
    }
    content << "\n";
    for (const Student* student : sampleStudents) {
        content << student->studentNo() << "|" << student->name();
        for (const auto& subject : subjects_) {
            auto it = grades_.find({student->studentNo(), subject.name});
            content << "|";
            if (it != grades_.end()) {
                content << util::formatDouble(it->second, 1);
            }
        }
        content << "\n";
    }
    try {
        storage::writeTextFile(path, content.str(), true);
    } catch (...) {
    }
}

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

const Student* GradeSystem::findStudent(const std::string& studentNo) const {
    for (const auto& student : students_) {
        if (student.studentNo() == studentNo) return &student;
    }
    return nullptr;
}

const Teacher* GradeSystem::findTeacher(const std::string& teacherNo) const {
    for (const auto& teacher : teachers_) {
        if (teacher.teacherNo() == teacherNo) return &teacher;
    }
    return nullptr;
}

const Admin* GradeSystem::findAdmin(const std::string& account) const {
    for (const auto& admin : admins_) {
        if (admin.account() == account) return &admin;
    }
    return nullptr;
}

Student* GradeSystem::findStudentMutable(const std::string& studentNo) {
    for (auto& student : students_) {
        if (student.studentNo() == studentNo) return &student;
    }
    return nullptr;
}

Teacher* GradeSystem::findTeacherMutable(const std::string& teacherNo) {
    for (auto& teacher : teachers_) {
        if (teacher.teacherNo() == teacherNo) return &teacher;
    }
    return nullptr;
}

const Subject* GradeSystem::findSubject(const std::string& name) const {
    for (const auto& subject : subjects_) {
        if (subject.name == name) return &subject;
    }
    return nullptr;
}

const Teacher* GradeSystem::teacherOfClass(
    const std::string& className) const {
    for (const auto& teacher : teachers_) {
        if (teacher.managedClass() == className) return &teacher;
    }
    return nullptr;
}

std::vector<Student> GradeSystem::allStudents() const {
    requireAdmin();
    std::vector<Student> result = students_;
    std::sort(result.begin(), result.end(),
              [](const Student& a, const Student& b) {
                  if (a.className() != b.className()) {
                      return a.className() < b.className();
                  }
                  return a.studentNo() < b.studentNo();
              });
    return result;
}

std::vector<Teacher> GradeSystem::allTeachers() const {
    requireAdmin();
    std::vector<Teacher> result = teachers_;
    std::sort(result.begin(), result.end(),
              [](const Teacher& a, const Teacher& b) {
                  return a.teacherNo() < b.teacherNo();
              });
    return result;
}

std::vector<Admin> GradeSystem::allAdmins() const {
    requireAdmin();
    return admins_;
}

std::vector<Subject> GradeSystem::allSubjects() const {
    requireLoggedIn();
    return subjects_;
}

std::vector<std::string> GradeSystem::allClasses() const {
    requireAdmin();
    std::set<std::string> names;
    for (const auto& student : students_) {
        if (!student.className().empty()) names.insert(student.className());
    }
    for (const auto& teacher : teachers_) {
        if (!teacher.managedClass().empty()) {
            names.insert(teacher.managedClass());
        }
    }
    return std::vector<std::string>(names.begin(), names.end());
}

std::vector<Student> GradeSystem::studentsInClass(
    const std::string& className, const std::string& keyword) const {
    requireLoggedIn();
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (teacher.managedClass() != className) {
            throw PermissionException("只能查询本人所辖班级的学生");
        }
    } else if (sessionRole_ != Role::Admin) {
        throw PermissionException("学生无权查看班级学生列表");
    }

    std::string key = util::toLower(util::trim(keyword));
    std::vector<Student> result;
    for (const auto& student : students_) {
        if (student.className() != className) continue;
        if (!key.empty()) {
            std::string haystack = util::toLower(
                student.studentNo() + " " + student.name() + " " +
                student.phone() + " " + student.gender() + " " +
                student.gradeName());
            if (haystack.find(key) == std::string::npos) continue;
        }
        result.push_back(student);
    }
    std::sort(result.begin(), result.end(),
              [](const Student& a, const Student& b) {
                  return a.studentNo() < b.studentNo();
              });
    return result;
}

bool GradeSystem::canViewStudent(const std::string& studentNo) const {
    if (!isLoggedIn()) return false;
    if (sessionRole_ == Role::Admin) return true;
    if (sessionRole_ == Role::Student) return sessionAccount_ == studentNo;
    if (sessionRole_ == Role::Teacher) {
        const Teacher* teacher = findTeacher(sessionAccount_);
        const Student* student = findStudent(studentNo);
        return teacher != nullptr && student != nullptr &&
               teacher->managedClass() == student->className();
    }
    return false;
}

void GradeSystem::requireCanViewStudent(
    const std::string& studentNo) const {
    requireLoggedIn();
    if (findStudent(studentNo) == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    if (!canViewStudent(studentNo)) {
        throw PermissionException("无权查看该学生的信息");
    }
}

std::optional<double> GradeSystem::gradeOf(
    const std::string& studentNo, const std::string& subject) const {
    requireCanViewStudent(studentNo);
    auto it = grades_.find({studentNo, subject});
    if (it == grades_.end()) return std::nullopt;
    return it->second;
}

std::vector<std::pair<Subject, std::optional<double>>>
GradeSystem::gradesOf(const std::string& studentNo) const {
    requireCanViewStudent(studentNo);
    std::vector<std::pair<Subject, std::optional<double>>> result;
    for (const auto& subject : subjects_) {
        auto it = grades_.find({studentNo, subject.name});
        if (it == grades_.end()) {
            result.emplace_back(subject, std::nullopt);
        } else {
            result.emplace_back(subject, it->second);
        }
    }
    return result;
}

std::vector<LoginRecord> GradeSystem::loginHistory(
    const std::string& account) const {
    requireLoggedIn();
    if (sessionRole_ != Role::Admin && account != sessionAccount_) {
        throw PermissionException("只能查看本人的登录记录");
    }
    std::vector<LoginRecord> result;
    for (const auto& record : loginRecords_) {
        if (record.account == account) result.push_back(record);
    }
    return result;
}

std::vector<LogEntry> GradeSystem::searchVisibleLogs(
    const std::string& keyword, const std::string& account,
    const std::string& date) const {
    requireLoggedIn();
    if (sessionRole_ == Role::Admin) {
        return operationLog_.search(keyword, account, date);
    }
    if (sessionRole_ == Role::Teacher) {
        return operationLog_.search(keyword, sessionAccount_, date);
    }
    throw PermissionException("学生无权查看操作日志");
}

void GradeSystem::clearLogs() {
    requireAdmin();
    operationLog_.clear();
    operationLog_.append(sessionAccount_, Role::Admin, "清空操作日志",
                         "清空全部历史日志（该清空行为已记录）");
}

ClassDataset GradeSystem::buildDataset(
    const std::string& className) const {
    ClassDataset dataset;
    dataset.className = className;
    dataset.subjects = subjects_;
    std::set<std::string> numbers;
    for (const auto& student : students_) {
        if (student.className() != className) continue;
        dataset.students.push_back(student);
        numbers.insert(student.studentNo());
    }
    for (const auto& item : grades_) {
        if (numbers.count(item.first.first) != 0) {
            dataset.grades.insert(item);
        }
    }
    return dataset;
}

ClassDataset GradeSystem::datasetOfClass(
    const std::string& className) const {
    requireLoggedIn();
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (teacher.managedClass() != className) {
            throw PermissionException("只能查看本人所辖班级的数据");
        }
    } else if (sessionRole_ != Role::Admin) {
        throw PermissionException("学生无权查看班级整体数据");
    }
    ClassDataset dataset = buildDataset(className);
    if (dataset.students.empty()) {
        throw ValidationException("该班级暂无学生：" +
                                  describeClass(className));
    }
    return dataset;
}

ClassStatistics GradeSystem::classStatistics(
    const std::string& className) const {
    return computeClassStatistics(datasetOfClass(className));
}

std::vector<RankRow> GradeSystem::classRanking(
    const std::string& className, RankSort sort,
    const std::string& subject, bool ascending) const {
    return computeClassRanking(datasetOfClass(className), sort, subject,
                               ascending);
}

std::vector<ScoreDistribution> GradeSystem::classDistribution(
    const std::string& className) const {
    return computeScoreDistribution(datasetOfClass(className));
}

StudentSummary GradeSystem::summarizeStudent(
    const std::string& studentNo) const {
    requireLoggedIn();
    const Student* student = findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    if (sessionRole_ == Role::Student && sessionAccount_ != studentNo) {
        throw PermissionException("只能查看本人的学业统计");
    }
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (student->className() != teacher.managedClass()) {
            throw PermissionException("只能查看本人所辖班级学生的统计");
        }
    }
    ClassDataset dataset = buildDataset(student->className());
    return computeStudentSummary(dataset, studentNo);
}

void GradeSystem::teacherUpdateStudent(const std::string& studentNo,
                                       const std::string& name,
                                       const std::string& gender,
                                       const std::string& phone) {
    const Teacher& teacher = requireTeacher();
    Student* student = findStudentMutable(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    if (student->className() != teacher.managedClass()) {
        throw PermissionException("只能编辑本人所辖班级的学生信息");
    }
    if (!util::isValidName(name)) {
        throw ValidationException("姓名不合法");
    }
    if (!isGenderValue(gender)) {
        throw ValidationException("性别只能为 男 / 女 / 其他");
    }
    if (!util::isValidPhone(phone)) {
        throw ValidationException("联系方式格式不合法");
    }

    student->setName(name);
    student->setGender(gender);
    student->setPhone(phone);
    saveUsers();
    logAction("修改学生信息",
              "学号 " + studentNo + "，姓名 " + name + "，性别 " + gender);
}

void GradeSystem::setGrade(const std::string& studentNo,
                           const std::string& subject, double score) {
    requireLoggedIn();
    if (sessionRole_ != Role::Teacher && sessionRole_ != Role::Admin) {
        throw PermissionException("学生无成绩录入/修改权限");
    }
    const Student* student = findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    if (findSubject(subject) == nullptr) {
        throw ValidationException("科目不存在：" + subject);
    }
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (student->className() != teacher.managedClass()) {
            throw PermissionException("只能录入本人所辖班级学生的成绩");
        }
    }
    if (!std::isfinite(score) || score < kMinScore || score > kMaxScore) {
        throw ValidationException("成绩必须在 0-100 之间");
    }
    score = std::round(score * 10.0) / 10.0;

    auto it = grades_.find({studentNo, subject});
    bool existed = (it != grades_.end());
    std::string oldText = existed ? util::formatDouble(it->second, 1) : "无";
    grades_[{studentNo, subject}] = score;
    saveGrades();

    logAction(existed ? "修改成绩" : "录入成绩",
              "学生 " + studentNo + "（" + student->name() + "）科目 " +
                  subject + "，" + oldText + " -> " +
                  util::formatDouble(score, 1));
}

void GradeSystem::deleteGrade(const std::string& studentNo,
                              const std::string& subject) {
    requireAdmin();
    const Student* student = findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    auto it = grades_.find({studentNo, subject});
    if (it == grades_.end()) {
        throw ValidationException("该成绩不存在：" + studentNo + " / " +
                                  subject);
    }
    double oldScore = it->second;
    grades_.erase(it);
    saveGrades();
    logAction("删除成绩",
              "学生 " + studentNo + "（" + student->name() + "）科目 " +
                  subject + "，原成绩 " + util::formatDouble(oldScore, 1));
}

ImportResult GradeSystem::importGrades(const std::string& filePath,
                                       bool applyValidOnly) {
    requireLoggedIn();
    if (sessionRole_ != Role::Teacher && sessionRole_ != Role::Admin) {
        throw PermissionException("仅教师或超级管理员可批量导入成绩");
    }
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (teacher.managedClass().empty()) {
            throw ValidationException("尚未分配管理班级，无法导入成绩");
        }
    }
    if (!storage::fileExists(filePath)) {
        throw AppException("导入文件不存在：" + filePath);
    }

    ImportResult result;
    result.file = filePath;

    std::vector<std::pair<int, std::string>> rows;
    std::vector<std::string> raw = storage::readLines(filePath);
    for (size_t i = 0; i < raw.size(); ++i) {
        std::string line = util::trim(raw[i]);
        if (line.empty() || line[0] == '#') continue;
        rows.emplace_back(static_cast<int>(i) + 1, line);
    }
    if (rows.empty()) {
        throw AppException("导入文件中没有有效数据行");
    }

    std::vector<std::string> header = parse::splitRow(rows[0].second);
    std::string firstCell = header.empty()
                                ? std::string()
                                : util::toLower(util::trim(header[0]));
    std::string secondCell =
        header.size() >= 2 ? util::toLower(util::trim(header[1]))
                           : std::string();
    bool detailHeader = false;
    if (header.size() == 3 &&
        (firstCell == "学号" || firstCell == "studentno" ||
         firstCell == "student_no" || firstCell == "studentid")) {
        std::string third =
            util::toLower(util::trim(header[2]));
        bool subjectHeader = secondCell == "科目" ||
                             secondCell == "subject" ||
                             secondCell == "课程";
        bool scoreHeader = third == "成绩" || third == "score" ||
                           third == "分数";
        detailHeader = subjectHeader && scoreHeader;
    }
    bool matrix = !detailHeader &&
                  (firstCell == "学号" || firstCell == "studentno" ||
                   firstCell == "student_no" || firstCell == "studentid" ||
                   header.size() > 3);

    std::vector<int> subjectCols;
    size_t dataStart = 0;
    if (matrix) {
        if (header.size() < 2) {
            throw ValidationException(
                "矩阵格式表头至少需要“学号”和一列科目");
        }
        bool hasNameCol = isNameHeader(header[1]);
        size_t startCol = hasNameCol ? 2 : 1;
        for (size_t col = startCol; col < header.size(); ++col) {
            std::string subjectName = util::trim(header[col]);
            if (subjectName.empty()) continue;
            if (findSubject(subjectName) == nullptr) {
                throw ValidationException("表头中的科目不存在：" +
                                          subjectName);
            }
            subjectCols.push_back(static_cast<int>(col));
        }
        if (subjectCols.empty()) {
            throw ValidationException("表头中未找到有效科目列");
        }
        dataStart = 1;
    } else {
        bool headerLike =
            detailHeader || firstCell == "学号" || firstCell == "studentno" ||
            firstCell == "student_no" || firstCell == "studentid" ||
            secondCell == "科目" || secondCell == "subject" ||
            secondCell == "课程";
        if (headerLike) dataStart = 1;
    }

    struct Pending {
        GradeKey key;
        double score;
    };
    std::vector<Pending> pending;
    std::set<GradeKey> acceptedKeys;
    std::set<int> errorLines;
    int validRows = 0;

    for (size_t r = dataStart; r < rows.size(); ++r) {
        int lineNo = rows[r].first;
        std::vector<std::string> fields = parse::splitRow(rows[r].second);
        ++result.totalRows;
        bool rowError = false;
        std::vector<Pending> rowPending;
        std::set<GradeKey> rowKeys;

        auto report = [&](const std::string& message) {
            result.errors.push_back("第 " + std::to_string(lineNo) +
                                    " 行：" + message);
            errorLines.insert(lineNo);
            rowError = true;
        };

        std::string studentNo =
            fields.empty() ? std::string() : util::trim(fields[0]);
        if (studentNo.empty()) {
            report("学号为空");
            continue;
        }
        const Student* student = findStudent(studentNo);
        if (student == nullptr) {
            report("学号不存在：" + studentNo);
            continue;
        }
        if (sessionRole_ == Role::Teacher) {
            const Teacher& teacher = requireTeacher();
            if (student->className() != teacher.managedClass()) {
                report("不是本班学生：" + studentNo);
                continue;
            }
        }

        auto addScore = [&](const std::string& subjectName,
                            const std::string& valueText) {
            std::string text = util::trim(valueText);
            if (text.empty()) return false;
            double score = 0.0;
            if (!util::tryParseDouble(text, score) || !std::isfinite(score) ||
                score < kMinScore || score > kMaxScore) {
                report("科目“" + subjectName + "”成绩非法：" + text +
                       "（应为 0-100）");
                return true;
            }
            score = std::round(score * 10.0) / 10.0;
            GradeKey key{studentNo, subjectName};
            if (rowKeys.count(key) || acceptedKeys.count(key)) {
                report("重复的成绩记录：" + studentNo + " / " + subjectName);
                return true;
            }
            rowKeys.insert(key);
            rowPending.push_back({key, score});
            return true;
        };

        bool anyScoreCell = false;
        if (matrix) {
            for (int col : subjectCols) {
                if (col >= static_cast<int>(fields.size())) continue;
                std::string subjectName = util::trim(header[col]);
                std::string text = util::trim(fields[col]);
                if (text.empty()) continue;
                anyScoreCell = true;
                addScore(subjectName, text);
            }
            if (!anyScoreCell && !rowError) {
                report("未填写任何成绩");
            }
        } else {
            if (fields.size() < 3) {
                report("明细格式应为：学号|科目|成绩");
                continue;
            }
            std::string subjectName = util::trim(fields[1]);
            if (subjectName.empty()) {
                report("科目为空");
                continue;
            }
            if (findSubject(subjectName) == nullptr) {
                report("科目不存在：" + subjectName);
                continue;
            }
            anyScoreCell = true;
            addScore(subjectName, fields[2]);
            if (!rowError && rowPending.empty()) {
                report("成绩为空");
            }
        }

        if (rowError) {
            continue;
        }
        for (const auto& item : rowPending) {
            pending.push_back(item);
            acceptedKeys.insert(item.key);
        }
        ++validRows;
    }

    if (result.totalRows == 0) {
        throw AppException("导入文件中没有成绩数据行");
    }
    result.validRows = validRows;

    if (!result.errors.empty() && !applyValidOnly) {
        result.applied = false;
        result.appliedRows = 0;
        result.skippedRows = 0;
        return result;
    }
    if (!result.errors.empty()) {
        result.skippedRows = static_cast<int>(errorLines.size());
    }

    for (const auto& item : pending) {
        grades_[item.key] = item.score;
    }
    result.applied = true;
    result.appliedRows = static_cast<int>(pending.size());
    saveGrades();

    std::string detail = "文件 " + filePath + "，写入 " +
                         std::to_string(result.appliedRows) + " 条成绩";
    if (!result.errors.empty()) {
        detail += "，跳过 " + std::to_string(result.skippedRows) + " 行";
    }
    logAction("批量导入成绩", detail);
    return result;
}

void GradeSystem::addStudent(const std::string& studentNoIn,
                             const std::string& name,
                             const std::string& gender,
                             const std::string& gradeName,
                             const std::string& className,
                             const std::string& phone,
                             const std::string& password) {
    requireAdmin();
    StudentRegistration reg;
    reg.studentNo = studentNoIn;
    reg.name = name;
    reg.gender = gender;
    reg.gradeName = gradeName;
    reg.className = className;
    reg.phone = phone;
    reg.password = password;
    Student student = prepareStudent(reg);
    const std::string account = student.studentNo();
    const std::string displayName = student.name();
    const std::string classValue = student.className();
    students_.push_back(std::move(student));
    saveUsers();
    logAction("新增学生账号",
              "学号 " + account + "，姓名 " + displayName + "，班级 " +
                  classValue);
}

Student GradeSystem::prepareStudent(const StudentRegistration& reg) {
    std::string studentNo = util::trim(reg.studentNo);
    std::string nameValue = util::trim(reg.name);
    std::string gradeValue = util::trim(reg.gradeName);
    std::string classValue = util::trim(reg.className);
    std::string phoneValue = util::trim(reg.phone);

    if (!util::isValidAccount(studentNo)) {
        throw ValidationException(
            "学号需为 3-20 位字母、数字或下划线");
    }
    if (findAnyUser(studentNo) != nullptr) {
        throw ValidationException("账号已存在：" + studentNo);
    }
    if (!util::isValidName(nameValue)) {
        throw ValidationException("姓名不合法");
    }
    if (!isGenderValue(reg.gender)) {
        throw ValidationException("性别只能为 男 / 女 / 其他");
    }
    if (gradeValue.empty() || gradeValue.size() > 40) {
        throw ValidationException("年级不能为空且不超过 40 字节");
    }
    if (classValue.empty() || classValue.size() > 40 ||
        util::containsPipe(classValue)) {
        throw ValidationException("班级不能为空、不能包含 '|'");
    }
    if (!util::isValidPhone(phoneValue)) {
        throw ValidationException("联系方式格式不合法");
    }
    if (!util::isValidPassword(reg.password)) {
        throw ValidationException("初始密码长度需为 6-32 位");
    }
    return Student(studentNo, util::makeStoredPassword(reg.password),
                   nameValue, reg.gender, gradeValue, classValue, phoneValue);
}

int GradeSystem::addStudentsBatch(
    const std::vector<StudentRegistration>& rows,
    std::vector<std::pair<size_t, std::string>>& failures) {
    requireAdmin();
    int added = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        try {
            Student student = prepareStudent(rows[i]);
            const std::string account = student.studentNo();
            const std::string displayName = student.name();
            const std::string classValue = student.className();
            students_.push_back(std::move(student));
            logAction("新增学生账号",
                      "学号 " + account + "，姓名 " + displayName +
                          "，班级 " + classValue);
            ++added;
        } catch (const AppException& e) {
            failures.emplace_back(i, e.what());
        }
    }
    // 关键优化：合法行全部加入内存后整批只写一次 users.txt，
    // 避免逐条 addStudent 时每次全量重写文件造成的 O(N²) 磁盘写入。
    if (added > 0) saveUsers();
    return added;
}

void GradeSystem::addTeacher(const std::string& teacherNoIn,
                             const std::string& name,
                             const std::string& managedClass,
                             const std::string& phone,
                             const std::string& password) {
    requireAdmin();
    TeacherRegistration reg;
    reg.teacherNo = teacherNoIn;
    reg.name = name;
    reg.managedClass = managedClass;
    reg.phone = phone;
    reg.password = password;
    Teacher teacher = prepareTeacher(reg);
    const std::string account = teacher.teacherNo();
    const std::string displayName = teacher.name();
    const std::string classValue = teacher.managedClass();
    teachers_.push_back(std::move(teacher));
    saveUsers();
    logAction("新增教师账号",
              "工号 " + account + "，姓名 " + displayName + "，管理班级 " +
                  classValue);
}

Teacher GradeSystem::prepareTeacher(const TeacherRegistration& reg) {
    std::string teacherNo = util::trim(reg.teacherNo);
    std::string nameValue = util::trim(reg.name);
    std::string classValue = util::trim(reg.managedClass);
    std::string phoneValue = util::trim(reg.phone);

    if (!util::isValidAccount(teacherNo)) {
        throw ValidationException(
            "教师工号需为 3-20 位字母、数字或下划线");
    }
    if (findAnyUser(teacherNo) != nullptr) {
        throw ValidationException("账号已存在：" + teacherNo);
    }
    if (!util::isValidName(nameValue)) {
        throw ValidationException("姓名不合法");
    }
    if (classValue.empty() || classValue.size() > 40 ||
        util::containsPipe(classValue)) {
        throw ValidationException("管理班级不能为空、不能包含 '|'");
    }
    if (!util::isValidPhone(phoneValue)) {
        throw ValidationException("联系方式格式不合法");
    }
    if (!util::isValidPassword(reg.password)) {
        throw ValidationException("初始密码长度需为 6-32 位");
    }
    return Teacher(teacherNo, util::makeStoredPassword(reg.password),
                   nameValue, classValue, phoneValue);
}

int GradeSystem::addTeachersBatch(
    const std::vector<TeacherRegistration>& rows,
    std::vector<std::pair<size_t, std::string>>& failures) {
    requireAdmin();
    int added = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        try {
            Teacher teacher = prepareTeacher(rows[i]);
            const std::string account = teacher.teacherNo();
            const std::string displayName = teacher.name();
            const std::string classValue = teacher.managedClass();
            teachers_.push_back(std::move(teacher));
            logAction("新增教师账号",
                      "工号 " + account + "，姓名 " + displayName +
                          "，管理班级 " + classValue);
            ++added;
        } catch (const AppException& e) {
            failures.emplace_back(i, e.what());
        }
    }
    if (added > 0) saveUsers();
    return added;
}

void GradeSystem::removeStudent(const std::string& studentNo) {
    requireAdmin();
    for (auto it = students_.begin(); it != students_.end(); ++it) {
        if (it->studentNo() != studentNo) continue;
        int removedGrades = 0;
        for (auto git = grades_.begin(); git != grades_.end();) {
            if (git->first.first == studentNo) {
                git = grades_.erase(git);
                ++removedGrades;
            } else {
                ++git;
            }
        }
        std::string name = it->name();
        students_.erase(it);
        saveUsers();
        saveGrades();
        logAction("删除学生账号",
                  "学号 " + studentNo + "（" + name + "），连带删除 " +
                      std::to_string(removedGrades) + " 条成绩");
        return;
    }
    throw ValidationException("学生不存在：" + studentNo);
}

void GradeSystem::removeTeacher(const std::string& teacherNo) {
    requireAdmin();
    for (auto it = teachers_.begin(); it != teachers_.end(); ++it) {
        if (it->teacherNo() != teacherNo) continue;
        std::string name = it->name();
        std::string className = it->managedClass();
        teachers_.erase(it);
        saveUsers();
        logAction("删除教师账号",
                  "工号 " + teacherNo + "（" + name + "），原管理班级 " +
                      describeClass(className));
        return;
    }
    throw ValidationException("教师不存在：" + teacherNo);
}

void GradeSystem::setAccountActive(const std::string& account, bool active) {
    requireAdmin();
    const User* target = findAnyUser(account);
    if (target == nullptr) {
        throw ValidationException("账号不存在：" + account);
    }
    if (target->role() == Role::Admin) {
        throw ValidationException("不允许禁用超级管理员账号");
    }
    for (auto& student : students_) {
        if (student.account() == account) {
            student.setActive(active);
            saveUsers();
            logAction(active ? "启用账号" : "禁用账号", "账号 " + account);
            return;
        }
    }
    for (auto& teacher : teachers_) {
        if (teacher.account() == account) {
            teacher.setActive(active);
            saveUsers();
            logAction(active ? "启用账号" : "禁用账号", "账号 " + account);
            return;
        }
    }
    throw AppException("修改账号状态失败");
}

void GradeSystem::adminUpdateStudent(const std::string& studentNo,
                                     const std::string& name,
                                     const std::string& gender,
                                     const std::string& gradeName,
                                     const std::string& className,
                                     const std::string& phone) {
    requireAdmin();
    Student* student = findStudentMutable(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    std::string nameValue = util::trim(name);
    std::string gradeValue = util::trim(gradeName);
    std::string classValue = util::trim(className);
    std::string phoneValue = util::trim(phone);
    if (!util::isValidName(nameValue)) {
        throw ValidationException("姓名不合法");
    }
    if (!isGenderValue(gender)) {
        throw ValidationException("性别只能为 男 / 女 / 其他");
    }
    if (gradeValue.empty() || gradeValue.size() > 40) {
        throw ValidationException("年级不能为空且不超过 40 字节");
    }
    if (classValue.empty() || classValue.size() > 40 ||
        util::containsPipe(classValue)) {
        throw ValidationException("班级不能为空、不能包含 '|'");
    }
    if (!util::isValidPhone(phoneValue)) {
        throw ValidationException("联系方式格式不合法");
    }
    student->setName(nameValue);
    student->setGender(gender);
    student->setGradeName(gradeValue);
    student->setClassName(classValue);
    student->setPhone(phoneValue);
    saveUsers();
    logAction("修改学生信息",
              "学号 " + studentNo + "，姓名 " + nameValue + "，班级 " +
                  classValue);
}

void GradeSystem::changeStudentNo(const std::string& oldStudentNoIn,
                                  const std::string& newStudentNoIn) {
    requireAdmin();
    const std::string oldNo = util::trim(oldStudentNoIn);
    const std::string newNo = util::trim(newStudentNoIn);
    Student* student = findStudentMutable(oldNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + oldNo);
    }
    if (newNo == oldNo) {
        throw ValidationException("新学号与原学号相同");
    }
    if (!util::isValidAccount(newNo)) {
        throw ValidationException("学号需为 3-20 位字母、数字或下划线");
    }
    if (findAnyUser(newNo) != nullptr) {
        throw ValidationException("账号已存在：" + newNo);
    }

    const std::string name = student->name();

    // 1) 成绩：把旧学号名下的全部记录迁移到新学号
    std::vector<std::pair<GradeKey, double>> movedGrades;
    for (auto it = grades_.begin(); it != grades_.end();) {
        if (it->first.first == oldNo) {
            movedGrades.push_back(*it);
            it = grades_.erase(it);
        } else {
            ++it;
        }
    }
    for (const auto& item : movedGrades) {
        grades_[{newNo, item.first.second}] = item.second;
    }

    // 2) 登录记录：账号列同步改为新学号
    int movedLogins = 0;
    for (auto& record : loginRecords_) {
        if (record.account == oldNo) {
            record.account = newNo;
            ++movedLogins;
        }
    }

    // 3) 账号本身与持久化文件
    student->setAccount(newNo);
    saveUsers();
    saveGrades();
    saveLoginRecords();

    // 4) 操作日志：历史条目改挂到新学号，并记录本次修改
    operationLog_.renameAccount(oldNo, newNo);
    logAction("修改学号", "学生 " + oldNo + "（" + name + "）学号改为 " +
                              newNo + "，同步迁移成绩 " +
                              std::to_string(movedGrades.size()) + " 条、登录记录 " +
                              std::to_string(movedLogins) + " 条");
}

void GradeSystem::adminUpdateTeacher(const std::string& teacherNo,
                                     const std::string& name,
                                     const std::string& managedClass,
                                     const std::string& phone) {
    requireAdmin();
    Teacher* teacher = findTeacherMutable(teacherNo);
    if (teacher == nullptr) {
        throw ValidationException("教师不存在：" + teacherNo);
    }
    std::string nameValue = util::trim(name);
    std::string classValue = util::trim(managedClass);
    std::string phoneValue = util::trim(phone);
    if (!util::isValidName(nameValue)) {
        throw ValidationException("姓名不合法");
    }
    if (classValue.empty() || classValue.size() > 40 ||
        util::containsPipe(classValue)) {
        throw ValidationException("管理班级不能为空、不能包含 '|'");
    }
    if (!util::isValidPhone(phoneValue)) {
        throw ValidationException("联系方式格式不合法");
    }
    for (const auto& other : teachers_) {
        if (other.teacherNo() != teacherNo &&
            other.managedClass() == classValue) {
            throw ValidationException("班级 " + classValue +
                                      " 已由教师 " + other.name() + " 管理");
        }
    }
    teacher->setName(nameValue);
    teacher->setManagedClass(classValue);
    teacher->setPhone(phoneValue);
    saveUsers();
    logAction("修改教师信息",
              "工号 " + teacherNo + "，姓名 " + nameValue + "，管理班级 " +
                  classValue);
}

void GradeSystem::assignTeacherClass(const std::string& teacherNo,
                                     const std::string& classNameIn) {
    requireAdmin();
    Teacher* teacher = findTeacherMutable(teacherNo);
    if (teacher == nullptr) {
        throw ValidationException("教师不存在：" + teacherNo);
    }
    std::string className = util::trim(classNameIn);
    if (className.empty() || className.size() > 40 ||
        util::containsPipe(className)) {
        throw ValidationException("班级名称不合法");
    }
    for (const auto& other : teachers_) {
        if (other.teacherNo() != teacherNo &&
            other.managedClass() == className) {
            throw ValidationException("班级 " + className + " 已由教师 " +
                                      other.name() + " 管理");
        }
    }
    teacher->setManagedClass(className);
    saveUsers();
    logAction("分配班级", "教师 " + teacherNo + "（" + teacher->name() +
                              "）管理班级 " + className);
}

void GradeSystem::addSubject(const std::string& nameIn, double credit) {
    requireAdmin();
    std::string name = util::trim(nameIn);
    if (name.empty() || name.size() > 40 || util::containsPipe(name)) {
        throw ValidationException("科目名称不能为空、不能包含 '|'");
    }
    if (findSubject(name) != nullptr) {
        throw ValidationException("科目已存在：" + name);
    }
    if (!std::isfinite(credit) || credit < 0.5 || credit > 10.0) {
        throw ValidationException("学分必须在 0.5-10 之间");
    }
    subjects_.emplace_back(name, credit);
    saveSubjects();
    logAction("新增科目", "科目 " + name + "，学分 " +
                              util::formatDouble(credit, 1));
}

void GradeSystem::removeSubject(const std::string& name) {
    requireAdmin();
    for (auto it = subjects_.begin(); it != subjects_.end(); ++it) {
        if (it->name != name) continue;
        int removed = 0;
        for (auto git = grades_.begin(); git != grades_.end();) {
            if (git->first.second == name) {
                git = grades_.erase(git);
                ++removed;
            } else {
                ++git;
            }
        }
        subjects_.erase(it);
        saveSubjects();
        saveGrades();
        logAction("删除科目",
                  "科目 " + name + "，连带删除 " +
                      std::to_string(removed) + " 条成绩");
        return;
    }
    throw ValidationException("科目不存在：" + name);
}

std::string GradeSystem::uniqueBackupName(
    const std::string& prefix) const {
    std::string base = prefix + "_" + util::nowFileStamp();
    std::string candidate = base;
    int suffix = 1;
    while (storage::directoryExists(backupDir_ + "/" + candidate)) {
        candidate = base + "_" + std::to_string(suffix++);
    }
    return candidate;
}

void GradeSystem::copyDataFilesTo(const std::string& targetDir) const {
    const std::vector<std::string> files = {
        "users.txt", "subjects.txt", "grades.txt",
        "login_records.txt", "operation.log",
    };
    for (const auto& file : files) {
        std::string source = dataDir_ + "/" + file;
        if (!storage::fileExists(source)) continue;
        if (!storage::copyFile(source, targetDir + "/" + file)) {
            throw AppException("备份文件失败：" + file);
        }
    }
}

std::string GradeSystem::createBackup() {
    requireAdmin();
    std::string name = uniqueBackupName("backup");
    std::string dir = backupDir_ + "/" + name;
    if (!storage::ensureDir(dir)) {
        throw AppException("无法创建备份目录：" + dir);
    }
    copyDataFilesTo(dir);
    logAction("创建数据备份", name);
    return dir;
}

std::vector<std::string> GradeSystem::listBackups() const {
    requireAdmin();
    std::vector<std::string> all = storage::listSubdirectories(backupDir_);
    std::vector<std::string> result;
    for (const auto& name : all) {
        if (startsWith(name, "backup_")) result.push_back(name);
    }
    return result;
}

void GradeSystem::restoreBackup(const std::string& backupName) {
    requireAdmin();
    if (backupName.empty() || backupName.find('/') != std::string::npos ||
        backupName.find('\\') != std::string::npos ||
        !startsWith(backupName, "backup_")) {
        throw ValidationException("备份名称不合法");
    }
    std::string dir = backupDir_ + "/" + backupName;
    if (!storage::directoryExists(dir)) {
        throw ValidationException("备份不存在：" + backupName);
    }
    std::string backupUsers = dir + "/users.txt";
    if (!storage::fileExists(backupUsers)) {
        throw ValidationException("该备份缺少用户数据，无法恢复");
    }

    bool hasCurrentAdmin = false;
    for (const auto& line : storage::readLines(backupUsers)) {
        std::vector<std::string> fields = util::split(line, '|');
        if (fields.size() >= 2 && fields[0] == "ADMIN" &&
            fields[1] == sessionAccount_) {
            hasCurrentAdmin = true;
            break;
        }
    }
    if (!hasCurrentAdmin) {
        throw ValidationException(
            "备份中不包含当前管理员账号，已拒绝恢复");
    }

    createBackup();

    const std::vector<std::string> files = {
        "users.txt", "subjects.txt", "grades.txt",
        "login_records.txt", "operation.log",
    };
    for (const auto& file : files) {
        std::string source = dir + "/" + file;
        if (!storage::fileExists(source)) continue;
        if (!storage::copyFile(source, dataDir_ + "/" + file)) {
            throw AppException("恢复文件失败：" + file);
        }
    }

    loadAll();
    operationLog_.load();
    if (findAdmin(sessionAccount_) == nullptr) {
        sessionAccount_.clear();
        sessionRole_ = Role::Unknown;
        throw AuthException("恢复完成，但当前账号不存在，请重新登录");
    }
    logAction("恢复数据备份", backupName);
}

std::string GradeSystem::sanitizeForFile(const std::string& text) const {
    std::string out;
    bool lastUnderscore = false;
    bool hasNonAscii = false;
    for (unsigned char c : text) {
        if (c < 0x80 && (std::isalnum(c) || c == '-')) {
            out.push_back(static_cast<char>(c));
            lastUnderscore = false;
        } else {
            if (c >= 0x80) hasNonAscii = true;
            if (!lastUnderscore) {
                out.push_back('_');
                lastUnderscore = true;
            }
        }
    }
    size_t begin = out.find_first_not_of('_');
    if (begin == std::string::npos) {
        out.clear();
    } else {
        size_t end = out.find_last_not_of('_');
        out = out.substr(begin, end - begin + 1);
    }
    std::hash<std::string> hasher;
    if (out.empty()) {
        out = "c" + std::to_string(hasher(text) % 1000000);
    } else if (hasNonAscii) {
        std::ostringstream suffix;
        suffix << std::hex << (hasher(text) % 0x10000);
        out += "_" + suffix.str();
    }
    if (out.size() > 60) out.resize(60);
    return out;
}

}
