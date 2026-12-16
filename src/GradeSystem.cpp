#include "GradeSystem.h"

#include "storage.h"
#include "utils.h"

#include <algorithm>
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

}  // namespace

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
