#include "ConsoleUI.h"

#include "Report.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace sgs {

namespace {

std::string yesNoStatus(bool active) { return active ? "正常" : "已禁用"; }

std::string displayPhone(const std::string& phone) {
    return phone.empty() ? "—" : phone;
}

std::string normalizeGender(const std::string& value) {
    if (value == "1" || value == "男") return "男";
    if (value == "2" || value == "女") return "女";
    if (value == "3" || value == "其他") return "其他";
    return value;
}

std::vector<std::string> splitImportRow(const std::string& line) {
    char delim = ',';
    if (line.find('\t') != std::string::npos) {
        delim = '\t';
    } else if (line.find('|') != std::string::npos) {
        delim = '|';
    }
    return util::split(line, delim);
}

std::string rankOrDash(int rank) {
    return rank > 0 ? std::to_string(rank) : "—";
}

std::optional<double> promptScore(const std::string& prompt) {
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

std::vector<Student> filterStudents(const std::vector<Student>& students,
                                    const std::string& keyword) {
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

void ConsoleUI::run() {
    while (true) {
        try {
            if (!mainMenu()) break;
        } catch (const InputClosed&) {
            break;
        } catch (const AppException& e) {
            util::showError(e.what());
            util::pause();
        } catch (const std::exception& e) {
            util::showError(std::string("系统异常：") + e.what());
            util::pause();
        }
    }
    std::cout << "\n感谢使用学生成绩管理系统，再见！\n";
}

bool ConsoleUI::mainMenu() {
    util::clearScreen();
    util::showTitle("学生成绩管理系统");
    std::cout << "  1. 登录\n"
              << "  2. 系统说明与演示账号\n"
              << "  0. 退出系统\n\n";
    int choice = util::readInt("请选择 [0-2]: ", 0, 2);
    switch (choice) {
        case 0:
            return false;
        case 2:
            showSystemInfo();
            return true;
        default:
            loginFlow();
            return true;
    }
}

void ConsoleUI::showSystemInfo() const {
    util::clearScreen();
    util::showTitle("系统说明");
    std::cout
        << "本系统为面向对象程序设计课程实践项目：学生成绩管理系统。\n"
        << "三类用户权限：\n"
        << "  学生：只读查看本人信息、成绩、排名，导出个人报表，修改本人密码。\n"
        << "  教师（班主任）：管理本班学生信息、录入成绩、排名统计、批量导入、\n"
        << "                  导出班级报表、查看本人操作日志。\n"
        << "  超级管理员：全局账号管理、全量数据维护、科目/班级管理、备份恢复、\n"
        << "              日志检索与清空。\n\n"
        << "首次运行会自动生成演示账号（如已修改密码，请以实际为准）：\n"
        << "  超级管理员：admin / admin123\n"
        << "  教师：T001 / teacher123（计算机2301）\n"
        << "  教师：T002 / teacher123（计算机2302）\n"
        << "  学生：S2301001 / 123456（计算机2301）\n"
        << "  学生：S2302001 / 123456（计算机2302）\n\n"
        << "数据目录：data/    导出目录：exports/    报表目录：reports/\n"
        << "批量导入目录：import/（其中 sample_grades.txt 为示例文件）\n\n";
    util::showWarning("首次登录后请及时修改密码；本系统为课程演示项目，请勿存放真实敏感数据。");
    util::pause();
}

void ConsoleUI::loginFlow() {
    while (true) {
        util::clearScreen();
        util::showTitle("用户登录");
        std::cout << "请输入账号和密码。账号由超级管理员统一分配。\n"
                  << "（账号直接留空可返回主菜单）\n\n";
        std::string account = util::readLine("账号: ", true);
        if (account.empty()) return;
        std::string password = util::readPassword("密码: ");

        try {
            const User* user = system_.login(account, password);
            Role role = user->role();
            std::string sessionAccount = user->account();
            std::string displayName = user->name();
            util::showSuccess("登录成功，欢迎 " + displayName + "（" +
                              roleName(role) + "）");
            util::pause();

            try {
                if (role == Role::Student) {
                    studentMenu(sessionAccount);
                } else if (role == Role::Teacher) {
                    teacherMenu(sessionAccount);
                } else if (role == Role::Admin) {
                    adminMenu(sessionAccount);
                }
            } catch (...) {
                system_.logout();
                throw;
            }
            system_.logout();
            util::showInfo("您已安全退出登录。");
            util::pause();
            return;
        } catch (const AuthException& e) {
            util::showError(e.what());
            util::pause();
        }
    }
}

void ConsoleUI::runGuarded(const std::function<void()>& action) {
    try {
        action();
    } catch (const InputClosed&) {
        throw;
    } catch (const AppException& e) {
        util::showError(e.what());
    } catch (const std::exception& e) {
        util::showError(std::string("系统异常：") + e.what());
    }
    util::pause();
}

void ConsoleUI::changePasswordFlow() {
    util::clearScreen();
    util::showTitle("修改登录密码");
    std::cout << "密码长度需为 6-32 位，且不能包含空白字符。\n\n";
    std::string oldPassword = util::readPassword("原密码: ");
    std::string newPassword = util::readPassword("新密码: ");
    std::string confirm = util::readPassword("确认新密码: ");
    if (newPassword != confirm) {
        throw ValidationException("两次输入的新密码不一致");
    }
    system_.changeOwnPassword(oldPassword, newPassword);
    util::showSuccess("密码修改成功，请牢记新密码。");
}

void ConsoleUI::printStudentTable(
    const std::vector<Student>& students) const {
    std::cout << util::padRight("学号", 14) << util::padRight("姓名", 12)
              << util::padRight("性别", 8) << util::padRight("年级", 12)
              << util::padRight("班级", 20) << util::padRight("联系方式", 18)
              << util::padRight("状态", 8) << "\n";
    util::showLine('-', 92);
    for (const auto& student : students) {
        std::cout << util::padRight(
                         util::truncateDisplay(student.studentNo(), 13), 14)
                  << util::padRight(
                         util::truncateDisplay(student.name(), 11), 12)
                  << util::padRight(student.gender(), 8)
                  << util::padRight(
                         util::truncateDisplay(student.gradeName(), 11), 12)
                  << util::padRight(
                         util::truncateDisplay(student.className(), 19), 20)
                  << util::padRight(
                         util::truncateDisplay(displayPhone(student.phone()),
                                               17),
                         18)
                  << util::padRight(yesNoStatus(student.active()), 8) << "\n";
    }
    if (students.empty()) {
        std::cout << "（无学生记录）\n";
    }
}

void ConsoleUI::printTeacherTable(
    const std::vector<Teacher>& teachers) const {
    std::cout << util::padRight("工号", 14) << util::padRight("姓名", 12)
              << util::padRight("管理班级", 20)
              << util::padRight("联系方式", 18)
              << util::padRight("状态", 8) << "\n";
    util::showLine('-', 74);
    for (const auto& teacher : teachers) {
        std::cout << util::padRight(
                         util::truncateDisplay(teacher.teacherNo(), 13), 14)
                  << util::padRight(
                         util::truncateDisplay(teacher.name(), 11), 12)
                  << util::padRight(
                         util::truncateDisplay(
                             teacher.managedClass().empty()
                                 ? "（未分配）"
                                 : teacher.managedClass(),
                             19),
                         20)
                  << util::padRight(
                         util::truncateDisplay(displayPhone(teacher.phone()),
                                               17),
                         18)
                  << util::padRight(yesNoStatus(teacher.active()), 8) << "\n";
    }
    if (teachers.empty()) {
        std::cout << "（无教师记录）\n";
    }
}

void ConsoleUI::printAccountTable() const {
    std::vector<Admin> admins = system_.allAdmins();
    std::vector<Teacher> teachers = system_.allTeachers();
    std::vector<Student> students = system_.allStudents();

    util::clearScreen();
    util::showTitle("全部账号列表");
    std::cout << util::padRight("角色", 16) << util::padRight("账号", 16)
              << util::padRight("姓名", 12) << util::padRight("状态", 10)
              << util::padRight("班级 / 管理班级", 24) << "\n";
    util::showLine('-', 80);
    for (const auto& admin : admins) {
        std::cout << util::padRight("超级管理员", 16)
                  << util::padRight(admin.account(), 16)
                  << util::padRight(admin.name(), 12)
                  << util::padRight(yesNoStatus(admin.active()), 10)
                  << util::padRight("—", 24) << "\n";
    }
    for (const auto& teacher : teachers) {
        std::cout << util::padRight("教师", 16)
                  << util::padRight(teacher.teacherNo(), 16)
                  << util::padRight(teacher.name(), 12)
                  << util::padRight(yesNoStatus(teacher.active()), 10)
                  << util::padRight(
                         teacher.managedClass().empty() ? "（未分配）"
                                                        : teacher.managedClass(),
                         24)
                  << "\n";
    }
    for (const auto& student : students) {
        std::cout << util::padRight("学生", 16)
                  << util::padRight(student.studentNo(), 16)
                  << util::padRight(student.name(), 12)
                  << util::padRight(yesNoStatus(student.active()), 10)
                  << util::padRight(student.className(), 24) << "\n";
    }
    std::cout << "\n共计 " << admins.size() + teachers.size() + students.size()
              << " 个账号。\n";
}

void ConsoleUI::printStudentGrades(const std::string& studentNo) const {
    StudentSummary summary = system_.summarizeStudent(studentNo);
    const Student* student = system_.findStudent(studentNo);

    util::clearScreen();
    util::showTitle("成绩明细 - " + summary.name);
    if (student != nullptr) {
        std::cout << "学号：" << student->studentNo()
                  << "    班级：" << student->className()
                  << "    年级：" << student->gradeName() << "\n\n";
    }
    std::cout << util::padRight("科目", 12) << util::padLeft("学分", 8)
              << util::padLeft("成绩", 8) << util::padLeft("等级", 8)
              << util::padLeft("绩点", 7) << util::padLeft("班级平均", 10)
              << util::padLeft("单科排名", 12) << "\n";
    util::showLine('-', 68);
    for (const auto& item : summary.subjects) {
        std::cout << util::padRight(item.subject, 12)
                  << util::padLeft(util::formatDouble(item.credit, 1), 8)
                  << util::padLeft(item.score
                                       ? util::formatDouble(*item.score, 1)
                                       : "—",
                                   8)
                  << util::padLeft(item.score ? gradeLevel(*item.score) : "—",
                                   8)
                  << util::padLeft(item.score
                                       ? util::formatDouble(
                                             gradePoint(*item.score), 1)
                                       : "—",
                                   7)
                  << util::padLeft(item.gradedCount > 0
                                       ? util::formatDouble(item.classAverage, 1)
                                       : "—",
                                   10)
                  << util::padLeft(
                         item.rank > 0
                             ? std::to_string(item.rank) + "/" +
                                   std::to_string(item.gradedCount)
                             : "—",
                         12)
                  << "\n";
    }
    util::showLine('-', 68);
    std::cout << "已录入科目：" << summary.gradedCount << " / "
              << summary.subjects.size()
              << "    总分：" << util::formatDouble(summary.total, 1)
              << "    平均分：" << util::formatDouble(summary.average, 1)
              << "    GPA：" << util::formatDouble(summary.gpa, 2) << "\n";
    std::cout << "班级人数：" << summary.classSize
              << "    总分排名：" << rankOrDash(summary.totalRank)
              << "    平均分排名：" << rankOrDash(summary.averageRank) << "\n";
    if (summary.gradedCount == 0) {
        util::showWarning("该学生暂无已录入成绩。");
    }
    std::cout << "说明：排名基于已录入成绩，并列成绩同名次、后续跳号。\n";
}

void ConsoleUI::printLogs(const std::vector<LogEntry>& entries) const {
    if (entries.empty()) {
        util::showInfo("没有符合条件的日志记录。");
        return;
    }
    const size_t maxShow = 50;
    size_t total = entries.size();
    size_t shown = std::min(total, maxShow);
    std::cout << util::padRight("时间", 22) << util::padRight("账号", 14)
              << util::padRight("身份", 12) << util::padRight("操作", 18)
              << "详情\n";
    util::showLine('-', 96);
    for (size_t i = 0; i < shown; ++i) {
        const auto& entry = entries[total - 1 - i];
        std::cout << util::padRight(entry.time, 22)
                  << util::padRight(
                         util::truncateDisplay(entry.account, 13), 14)
                  << util::padRight(entry.roleText(), 12)
                  << util::padRight(
                         util::truncateDisplay(entry.action, 17), 18)
                  << util::truncateDisplay(entry.detail, 46) << "\n";
    }
    if (total > shown) {
        std::cout << "……共 " << total << " 条，仅显示最近 " << shown
                  << " 条。\n";
    } else {
        std::cout << "共 " << total << " 条记录。\n";
    }
}

void ConsoleUI::printLoginRecords(
    const std::vector<LoginRecord>& records) const {
    if (records.empty()) {
        util::showInfo("暂无登录记录。");
        return;
    }
    const size_t maxShow = 20;
    size_t total = records.size();
    size_t shown = std::min(total, maxShow);
    std::cout << util::padRight("登录时间", 24)
              << util::padRight("身份", 12)
              << util::padRight("结果", 10) << "\n";
    util::showLine('-', 46);
    for (size_t i = 0; i < shown; ++i) {
        const auto& record = records[total - 1 - i];
        std::cout << util::padRight(record.time, 24)
                  << util::padRight(roleName(record.role), 12)
                  << util::padRight(record.resultText(), 10) << "\n";
    }
    if (total > shown) {
        std::cout << "……共 " << total << " 条，仅显示最近 " << shown
                  << " 条。\n";
    }
}

std::optional<std::string> ConsoleUI::chooseStudentNo(
    const std::vector<Student>& students) const {
    if (students.empty()) {
        util::showWarning("当前没有可选学生。");
        return std::nullopt;
    }
    while (true) {
        std::string studentNo =
            util::readLine("请输入学生学号（直接回车取消）: ", true);
        if (studentNo.empty()) return std::nullopt;
        for (const auto& student : students) {
            if (student.studentNo() == studentNo) return studentNo;
        }
        util::showWarning("该学号不在当前列表中，请重新输入。");
    }
}

std::optional<std::string> ConsoleUI::chooseSubject() const {
    std::vector<Subject> subjects = system_.allSubjects();
    if (subjects.empty()) {
        util::showWarning("系统中还没有科目，请联系超级管理员。");
        return std::nullopt;
    }
    util::showTitle("科目列表");
    for (size_t i = 0; i < subjects.size(); ++i) {
        std::cout << "  " << i + 1 << ". " << subjects[i].name << "（学分 "
                  << util::formatDouble(subjects[i].credit, 1) << "）\n";
    }
    int index = util::readInt(
        "请选择科目编号（0 取消）: ", 0, static_cast<int>(subjects.size()));
    if (index == 0) return std::nullopt;
    return subjects[static_cast<size_t>(index) - 1].name;
}

std::optional<std::string> ConsoleUI::chooseClass() const {
    std::vector<std::string> classes = system_.allClasses();
    if (classes.empty()) {
        util::showWarning("系统中还没有班级数据。");
        return std::nullopt;
    }
    util::showTitle("班级列表");
    for (size_t i = 0; i < classes.size(); ++i) {
        std::cout << "  " << i + 1 << ". " << classes[i] << "\n";
    }
    int index = util::readInt(
        "请选择班级编号（0 取消）: ", 0, static_cast<int>(classes.size()));
    if (index == 0) return std::nullopt;
    return classes[static_cast<size_t>(index) - 1];
}

std::optional<std::string> ConsoleUI::chooseTeacherNo() const {
    std::vector<Teacher> teachers = system_.allTeachers();
    if (teachers.empty()) {
        util::showWarning("系统中还没有教师账号。");
        return std::nullopt;
    }
    printTeacherTable(teachers);
    while (true) {
        std::string teacherNo =
            util::readLine("请输入教师工号（直接回车取消）: ", true);
        if (teacherNo.empty()) return std::nullopt;
        for (const auto& teacher : teachers) {
            if (teacher.teacherNo() == teacherNo) return teacherNo;
        }
        util::showWarning("教师工号不存在，请重新输入。");
    }
}

std::optional<std::string> ConsoleUI::selectImportFile() const {
    std::vector<std::string> files =
        storage::listFileNames(system_.importDir(), ".txt");
    if (files.empty()) {
        util::showWarning(
            "import/ 目录下没有 .txt 文件，请先将文件放入该目录。");
        return std::nullopt;
    }
    std::cout << "可用文件（import/ 目录）：\n";
    for (size_t i = 0; i < files.size(); ++i) {
        std::cout << "  " << i + 1 << ". " << files[i] << "\n";
    }
    while (true) {
        std::string input = util::readLine(
            "\n请选择文件编号或直接输入文件路径（0 取消）: ", true);
        if (input.empty() || input == "0") return std::nullopt;
        int index = 0;
        if (util::tryParseInt(input, index)) {
            if (index < 1 || index > static_cast<int>(files.size())) {
                util::showWarning("文件编号超出范围，请重新选择。");
                continue;
            }
            return system_.importDir() + "/" +
                   files[static_cast<size_t>(index) - 1];
        }
        return input;
    }
}

std::optional<ConsoleUI::RankingChoice> ConsoleUI::askRankingChoice() const {
    std::cout << "\n请选择排名依据：\n"
              << "  1. 总分\n"
              << "  2. 平均分\n"
              << "  3. 单科成绩\n"
              << "  0. 取消\n";
    int choice = util::readInt("请选择 [0-3]: ", 0, 3);
    if (choice == 0) return std::nullopt;

    RankingChoice result;
    if (choice == 1) {
        result.sort = RankSort::ByTotal;
    } else if (choice == 2) {
        result.sort = RankSort::ByAverage;
    } else {
        auto subject = chooseSubject();
        if (!subject) return std::nullopt;
        result.sort = RankSort::BySubject;
        result.subject = *subject;
    }
    int order =
        util::readInt("排序方式（1 降序 / 2 升序）: ", 1, 2);
    result.ascending = (order == 2);
    return result;
}

bool ConsoleUI::openFile(const std::string& path) const {
#ifdef _WIN32
    std::string command = "start \"\" \"" + path + "\"";
    return std::system(command.c_str()) == 0;
#else
    std::string command = "xdg-open \"" + path + "\" >/dev/null 2>&1";
    return std::system(command.c_str()) == 0;
#endif
}

void ConsoleUI::maybeOpen(const std::string& path,
                          const std::string& label) const {
    if (!util::readYesNo("是否立即打开" + label + "？", false)) return;
    if (openFile(path)) {
        util::showInfo("已使用系统默认程序打开。");
    } else {
        util::showWarning("自动打开失败，请手动打开：" + path);
    }
}

void ConsoleUI::studentMenu(const std::string& account) {
    while (true) {
        const Student* student = system_.findStudent(account);
        if (student == nullptr) {
            util::showError("当前学生账号不存在，已退出。");
            return;
        }
        util::clearScreen();
        util::showTitle("学生功能菜单");
        std::cout << "当前用户：" << student->name() << "（"
                  << student->studentNo() << "）    班级："
                  << student->className() << "\n\n";
        std::cout << "  1. 查看个人信息\n"
                  << "  2. 查看个人成绩（含总分、平均分、GPA）\n"
                  << "  3. 查看学业排名（总分 / 平均分 / 单科）\n"
                  << "  4. 查看个人登录记录\n"
                  << "  5. 修改登录密码\n"
                  << "  6. 导出个人成绩报表\n"
                  << "  0. 退出登录\n\n";
        int choice = util::readInt("请选择 [0-6]: ", 0, 6);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] { studentProfile(account); });
                break;
            case 2:
                runGuarded([&] { printStudentGrades(account); });
                break;
            case 3:
                runGuarded([&] { studentRanking(account); });
                break;
            case 4:
                runGuarded([&] { studentLoginHistory(account); });
                break;
            case 5:
                runGuarded([&] { changePasswordFlow(); });
                break;
            case 6:
                runGuarded([&] { studentExport(account); });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::studentProfile(const std::string& account) const {
    const Student* student = system_.findStudent(account);
    if (student == nullptr) {
        throw ValidationException("学生账号不存在");
    }
    util::clearScreen();
    util::showTitle("个人信息");
    std::cout << util::padRight("学号", 12) << student->studentNo() << "\n"
              << util::padRight("姓名", 12) << student->name() << "\n"
              << util::padRight("性别", 12) << student->gender() << "\n"
              << util::padRight("年级", 12) << student->gradeName() << "\n"
              << util::padRight("班级", 12) << student->className() << "\n"
              << util::padRight("联系方式", 12) << displayPhone(student->phone())
              << "\n"
              << util::padRight("账号状态", 12) << yesNoStatus(student->active())
              << "\n\n";
    std::cout << "说明：个人信息由教师或超级管理员维护，学生仅可查看。\n";
}

void ConsoleUI::studentRanking(const std::string& account) const {
    StudentSummary summary = system_.summarizeStudent(account);
    util::clearScreen();
    util::showTitle("学业排名 - " + summary.name);
    std::cout << "班级：" << summary.className
              << "    班级人数：" << summary.classSize << "\n\n";
    std::cout << "总分：" << util::formatDouble(summary.total, 1)
              << "    总分排名：" << rankOrDash(summary.totalRank)
              << " / " << summary.classSize << "\n";
    std::cout << "平均分：" << util::formatDouble(summary.average, 1)
              << "    平均分排名：" << rankOrDash(summary.averageRank)
              << " / " << summary.classSize << "\n";
    std::cout << "GPA：" << util::formatDouble(summary.gpa, 2)
              << "    已录入科目：" << summary.gradedCount << " / "
              << summary.subjects.size() << "\n\n";
    std::cout << util::padRight("科目", 14) << util::padLeft("成绩", 10)
              << util::padLeft("班级平均", 12) << util::padLeft("单科排名", 14)
              << "\n";
    util::showLine('-', 52);
    for (const auto& item : summary.subjects) {
        std::cout << util::padRight(item.subject, 14)
                  << util::padLeft(item.score
                                       ? util::formatDouble(*item.score, 1)
                                       : "—",
                                   10)
                  << util::padLeft(item.gradedCount > 0
                                       ? util::formatDouble(item.classAverage, 1)
                                       : "—",
                                   12)
                  << util::padLeft(
                         item.rank > 0
                             ? std::to_string(item.rank) + " / " +
                                   std::to_string(item.gradedCount)
                             : "—",
                         14)
                  << "\n";
    }
    std::cout << "\n说明：排名基于已录入成绩，并列成绩同名次、后续跳号。\n";
}

void ConsoleUI::studentLoginHistory(const std::string& account) const {
    std::vector<LoginRecord> records = system_.loginHistory(account);
    util::clearScreen();
    util::showTitle("个人登录记录");
    printLoginRecords(records);
}

void ConsoleUI::studentExport(const std::string& account) {
    util::clearScreen();
    util::showTitle("导出个人成绩报表");
    std::cout << "  1. 导出全部科目成绩\n"
              << "  2. 仅导出某一科目成绩\n"
              << "  0. 取消\n\n";
    int choice = util::readInt("请选择 [0-2]: ", 0, 2);
    if (choice == 0) return;

    std::string subject;
    if (choice == 2) {
        auto selected = chooseSubject();
        if (!selected) return;
        subject = *selected;
    }
    std::string path =
        report::exportStudentReport(system_, account, subject);
    system_.logAction("导出个人成绩报表",
                      (subject.empty() ? "全部科目 " : "单科 " + subject + " ") +
                          path);
    util::showSuccess("个人成绩报表已导出：");
    std::cout << "  " << path << "\n";
    util::showInfo("文件为 UTF-8 编码 TXT，可直接用记事本打开。");
}

void ConsoleUI::teacherMenu(const std::string& account) {
    while (true) {
        const Teacher* teacher = system_.findTeacher(account);
        if (teacher == nullptr) {
            util::showError("当前教师账号不存在，已退出。");
            return;
        }
        util::clearScreen();
        util::showTitle("教师功能菜单");
        std::cout << "当前用户：" << teacher->name() << "（"
                  << teacher->teacherNo() << "）    管理班级："
                  << (teacher->managedClass().empty()
                          ? "（未分配）"
                          : teacher->managedClass())
                  << "\n\n";
        if (teacher->managedClass().empty()) {
            util::showWarning("尚未分配管理班级，部分功能不可用。");
        }
        std::cout << "  1. 班级学生信息查询（支持模糊检索）\n"
                  << "  2. 编辑本班学生信息\n"
                  << "  3. 成绩录入 / 修改\n"
                  << "  4. 批量导入班级成绩\n"
                  << "  5. 班级排名（可切换升降序）\n"
                  << "  6. 班级学业统计\n"
                  << "  7. 生成可视化分析报告\n"
                  << "  8. 导出班级数据\n"
                  << "  9. 查看 / 导出我的操作日志\n"
                  << " 10. 修改登录密码\n"
                  << "  0. 退出登录\n\n";
        int choice = util::readInt("请选择 [0-10]: ", 0, 10);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] { teacherStudents(account); });
                break;
            case 2:
                runGuarded([&] { teacherEditStudent(account); });
                break;
            case 3:
                runGuarded([&] { teacherEnterGrade(account); });
                break;
            case 4:
                runGuarded([&] { teacherImportGrades(account); });
                break;
            case 5:
                if (teacher->managedClass().empty()) {
                    util::showWarning("尚未分配班级，无法查看排名。");
                    util::pause();
                } else {
                    teacherRankingMenu(account);
                }
                break;
            case 6:
                runGuarded([&] { teacherStatistics(account); });
                break;
            case 7:
                runGuarded([&] { teacherVisualReport(account); });
                break;
            case 8:
                if (teacher->managedClass().empty()) {
                    util::showWarning("尚未分配班级，无法导出班级数据。");
                    util::pause();
                } else {
                    teacherExportMenu(account);
                }
                break;
            case 9:
                runGuarded([&] { teacherLogs(account); });
                break;
            case 10:
                runGuarded([&] { changePasswordFlow(); });
                break;
            default:
                break;
        }
    }
}

std::string ConsoleUI::teacherClass(const std::string& account) const {
    const Teacher* teacher = system_.findTeacher(account);
    if (teacher == nullptr) {
        throw PermissionException("教师账号不存在");
    }
    if (teacher->managedClass().empty()) {
        throw ValidationException("尚未分配管理班级，请联系超级管理员");
    }
    return teacher->managedClass();
}

void ConsoleUI::teacherStudents(const std::string& account) const {
    std::string className = teacherClass(account);
    std::string keyword = util::readLine(
        "检索关键字（学号/姓名/联系方式，直接回车显示全部）: ", true);
    std::vector<Student> students =
        system_.studentsInClass(className, keyword);
    util::clearScreen();
    util::showTitle("班级学生信息 - " + className);
    printStudentTable(students);
    std::cout << "\n共 " << students.size() << " 名学生。\n";
}

void ConsoleUI::teacherEditStudent(const std::string& account) {
    std::string className = teacherClass(account);
    std::vector<Student> students = system_.studentsInClass(className);
    util::clearScreen();
    util::showTitle("编辑学生信息 - " + className);
    printStudentTable(students);
    auto studentNo = chooseStudentNo(students);
    if (!studentNo) return;
    const Student* student = system_.findStudent(*studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在");
    }

    util::clearScreen();
    util::showTitle("编辑学生信息");
    std::cout << "当前信息：" << student->studentNo() << " / "
              << student->name() << " / " << student->gender() << " / "
              << student->phone() << "\n\n";

    std::string name = util::readLine(
        "姓名 [" + student->name() + "]（回车保持不变）: ", true);
    if (name.empty()) name = student->name();

    int genderChoice = util::readInt(
        "性别（1 男 / 2 女 / 3 其他 / 0 保持不变）: ", 0, 3);
    std::string gender = student->gender();
    if (genderChoice == 1) gender = "男";
    if (genderChoice == 2) gender = "女";
    if (genderChoice == 3) gender = "其他";

    std::string phone = util::readLine(
        "联系方式 [" + displayPhone(student->phone()) +
            "]（回车保持不变）: ",
        true);
    if (phone.empty()) phone = student->phone();

    std::cout << "\n修改后：姓名 " << name << "，性别 " << gender
              << "，联系方式 " << displayPhone(phone) << "\n";
    if (!util::readYesNo("确认保存修改？", true)) {
        util::showInfo("已取消修改。");
        return;
    }
    system_.teacherUpdateStudent(*studentNo, name, gender, phone);
    util::showSuccess("学生信息修改成功。");
}

void ConsoleUI::teacherEnterGrade(const std::string& account) {
    std::string className = teacherClass(account);
    std::vector<Student> students = system_.studentsInClass(className);
    util::clearScreen();
    util::showTitle("成绩录入 / 修改 - " + className);
    printStudentTable(students);
    auto studentNo = chooseStudentNo(students);
    if (!studentNo) return;

    const Student* student = system_.findStudent(*studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在");
    }
    util::clearScreen();
    util::showTitle("成绩录入 / 修改 - " + student->name());
    auto subject = chooseSubject();
    if (!subject) return;

    auto current = system_.gradeOf(*studentNo, *subject);
    std::cout << "\n学生：" << student->name() << "（" << *studentNo
              << "）    科目：" << *subject << "    当前成绩："
              << (current ? util::formatDouble(*current, 1) : "未录入")
              << "\n";
    auto score = promptScore("请输入新成绩（0-100，直接回车取消）: ");
    if (!score) {
        util::showInfo("已取消。");
        return;
    }
    if (!util::readYesNo("确认提交该成绩？", true)) {
        util::showInfo("已取消。");
        return;
    }
    system_.setGrade(*studentNo, *subject, *score);
    util::showSuccess("成绩已保存：学生 " + student->name() + "，科目 " +
                      *subject + "，成绩 " +
                      util::formatDouble(*score, 1));
}

void ConsoleUI::teacherImportGrades(const std::string& account) {
    std::string className = teacherClass(account);
    util::clearScreen();
    util::showTitle("批量导入班级成绩 - " + className);
    std::cout << "支持两种文件格式：\n"
              << "  1) 明细格式：每行“学号|科目|成绩”（也支持逗号/制表符分隔）\n"
              << "  2) 矩阵格式：表头“学号|姓名|科目1|科目2...”，其后每行一名学生\n"
              << "说明：空单元格表示不录入；成绩必须在 0-100；\n"
              << "      系统会先整体校验，存在错误时默认不写入任何数据。\n"
              << "      教师只能导入本班学生的成绩。\n\n";

    std::vector<std::string> files =
        storage::listFileNames(system_.importDir(), ".txt");
    if (files.empty()) {
        util::showWarning("import/ 目录下没有 .txt 文件。请将成绩文件放入该目录后重试。");
        return;
    }
    std::cout << "可用文件（import/ 目录）：\n";
    for (size_t i = 0; i < files.size(); ++i) {
        std::cout << "  " << i + 1 << ". " << files[i] << "\n";
    }

    std::string path;
    while (true) {
        std::string input = util::readLine(
            "\n请选择文件编号或直接输入文件路径（0 取消）: ", true);
        if (input.empty() || input == "0") return;
        int index = 0;
        if (util::tryParseInt(input, index)) {
            if (index < 1 || index > static_cast<int>(files.size())) {
                util::showWarning("文件编号超出范围，请重新选择。");
                continue;
            }
            path = system_.importDir() + "/" +
                   files[static_cast<size_t>(index) - 1];
        } else {
            path = input;
        }
        break;
    }

    ImportResult result = system_.importGrades(path, false);
    auto showErrors = [&](const ImportResult& info) {
        if (info.errors.empty()) return;
        std::cout << "\n发现 " << info.errors.size() << " 个问题：\n";
        size_t limit = std::min<size_t>(info.errors.size(), 20);
        for (size_t i = 0; i < limit; ++i) {
            std::cout << "  " << info.errors[i] << "\n";
        }
        if (info.errors.size() > limit) {
            std::cout << "  ……其余 "
                      << info.errors.size() - limit << " 条已省略。\n";
        }
    };

    if (!result.errors.empty()) {
        showErrors(result);
        if (!result.applied) {
            std::cout << "\n共有 " << result.errors.size()
                      << " 个校验错误，未写入任何数据。\n";
            if (util::readYesNo("是否跳过错误行，仅导入有效数据？", false)) {
                result = system_.importGrades(path, true);
            } else {
                system_.logAction("批量导入成绩失败",
                                  "文件 " + path + "，校验未通过，未写入数据");
                util::showInfo("已取消导入。");
                return;
            }
        }
        if (!result.applied) {
            return;
        }
    }

    util::showSuccess("批量导入完成。");
    std::cout << "  数据行：" << result.totalRows
              << "    有效行：" << result.validRows
              << "    写入成绩：" << result.appliedRows << " 条";
    if (result.skippedRows > 0) {
        std::cout << "    跳过行：" << result.skippedRows;
    }
    std::cout << "\n";
}

void ConsoleUI::teacherRankingMenu(const std::string& account) {
    RankingChoice choice;
    while (true) {
        std::string className = teacherClass(account);
        util::clearScreen();
        util::showTitle("班级排名 - " + className);
        std::cout << "当前排序依据："
                  << (choice.sort == RankSort::ByTotal
                          ? "总分"
                          : (choice.sort == RankSort::ByAverage
                                 ? "平均分"
                                 : "单科（" + choice.subject + "）"))
                  << "    排序方式：" << (choice.ascending ? "升序" : "降序")
                  << "\n\n";
        std::cout << "  1. 查看总分排名\n"
                  << "  2. 查看平均分排名\n"
                  << "  3. 查看单科排名\n"
                  << "  4. 切换升序 / 降序\n"
                  << "  5. 导出当前排名表\n"
                  << "  0. 返回\n\n";
        int option = util::readInt("请选择 [0-5]: ", 0, 5);
        if (option == 0) return;
        switch (option) {
            case 1:
                choice.sort = RankSort::ByTotal;
                choice.subject.clear();
                runGuarded([&] {
                    report::printClassRanking(system_, className,
                                              choice.sort, choice.subject,
                                              choice.ascending);
                });
                break;
            case 2:
                choice.sort = RankSort::ByAverage;
                choice.subject.clear();
                runGuarded([&] {
                    report::printClassRanking(system_, className,
                                              choice.sort, choice.subject,
                                              choice.ascending);
                });
                break;
            case 3: {
                auto subject = chooseSubject();
                if (!subject) break;
                choice.sort = RankSort::BySubject;
                choice.subject = *subject;
                runGuarded([&] {
                    report::printClassRanking(system_, className,
                                              choice.sort, choice.subject,
                                              choice.ascending);
                });
                break;
            }
            case 4:
                choice.ascending = !choice.ascending;
                util::showInfo(std::string("已切换为") +
                               (choice.ascending ? "升序。" : "降序。"));
                util::pause();
                break;
            case 5:
                runGuarded([&] {
                    std::string path = report::exportClassRanking(
                        system_, className, choice.sort, choice.subject,
                        choice.ascending);
                    system_.logAction("导出班级数据", "排名表 " + path);
                    util::showSuccess("排名表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::teacherStatistics(const std::string& account) {
    std::string className = teacherClass(account);
    report::printClassStatistics(system_, className);
}

void ConsoleUI::teacherVisualReport(const std::string& account) {
    std::string className = teacherClass(account);
    report::VisualResult result =
        report::exportClassVisualReport(system_, className);
    system_.logAction("生成可视化分析报告", result.htmlPath);
    util::showSuccess("班级可视化分析报告已生成：");
    std::cout << "  HTML 报告：" << result.htmlPath << "\n"
              << "  统计 TXT：" << result.textPath << "\n";
    maybeOpen(result.htmlPath, "可视化报告");
}

void ConsoleUI::teacherExportMenu(const std::string& account) {
    while (true) {
        std::string className = teacherClass(account);
        util::clearScreen();
        util::showTitle("导出班级数据 - " + className);
        std::cout << "  1. 导出班级学生信息表\n"
                  << "  2. 导出班级全科成绩单\n"
                  << "  3. 导出班级排名表\n"
                  << "  4. 导出班级统计报表\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-4]: ", 0, 4);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    std::string path =
                        report::exportClassRoster(system_, className);
                    system_.logAction("导出班级数据", "学生信息表 " + path);
                    util::showSuccess("班级学生信息表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 2:
                runGuarded([&] {
                    std::string path =
                        report::exportClassGrades(system_, className);
                    system_.logAction("导出班级数据", "全科成绩单 " + path);
                    util::showSuccess("班级全科成绩单已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 3:
                runGuarded([&] {
                    auto rankingChoice = askRankingChoice();
                    if (!rankingChoice) return;
                    std::string path = report::exportClassRanking(
                        system_, className, rankingChoice->sort,
                        rankingChoice->subject, rankingChoice->ascending);
                    system_.logAction("导出班级数据", "排名表 " + path);
                    util::showSuccess("班级排名表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 4:
                runGuarded([&] {
                    std::string path =
                        report::exportClassStatistics(system_, className);
                    system_.logAction("导出班级数据", "统计报表 " + path);
                    util::showSuccess("班级统计报表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::teacherLogs(const std::string& account) {
    util::clearScreen();
    util::showTitle("我的操作日志");
    std::cout << "可查看本人登录、成绩录入、导出等操作记录。\n\n";
    std::string keyword = util::readLine(
        "关键字筛选（操作/详情/账号，直接回车为全部）: ", true);
    std::string date = util::readLine(
        "日期筛选 YYYY-MM-DD（直接回车为全部）: ", true);

    std::vector<LogEntry> entries =
        system_.searchVisibleLogs(keyword, account, date);
    printLogs(entries);
    if (!entries.empty() &&
        util::readYesNo("\n是否将当前查询结果导出为 TXT 文件？", false)) {
        std::string path =
            report::exportLogs(system_, entries, "teacher_" + account);
        system_.logAction("导出操作日志", path);
        util::showSuccess("操作日志已导出：");
        std::cout << "  " << path << "\n";
    }
}

void ConsoleUI::adminMenu(const std::string& account) {
    while (true) {
        const Admin* admin = system_.findAdmin(account);
        if (admin == nullptr) {
            util::showError("当前管理员账号不存在，已退出。");
            return;
        }
        util::clearScreen();
        util::showTitle("超级管理员功能菜单");
        std::cout << "当前用户：" << admin->name() << "（" << admin->account()
                  << "）\n\n";
        std::cout << "  1. 账号管理\n"
                  << "  2. 学生数据管理\n"
                  << "  3. 成绩数据管理\n"
                  << "  4. 科目管理\n"
                  << "  5. 班级管理\n"
                  << "  6. 班级统计与可视化\n"
                  << "  7. 数据备份与恢复\n"
                  << "  8. 操作日志管理\n"
                  << "  9. 修改登录密码\n"
                  << "  0. 退出登录\n\n";
        int choice = util::readInt("请选择 [0-9]: ", 0, 9);
        if (choice == 0) return;
        switch (choice) {
            case 1: adminAccounts(); break;
            case 2: adminStudents(); break;
            case 3: adminGrades(); break;
            case 4: adminSubjects(); break;
            case 5: adminClasses(); break;
            case 6: adminStatistics(); break;
            case 7: adminBackups(); break;
            case 8: adminLogs(); break;
            case 9:
                runGuarded([&] { changePasswordFlow(); });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::adminAccounts() {
    while (true) {
        util::clearScreen();
        util::showTitle("账号管理");
        std::cout << "  1. 查看全部账号\n"
                  << "  2. 新增学生账号\n"
                  << "  3. 新增教师账号\n"
                  << "  4. 删除学生账号\n"
                  << "  5. 删除教师账号\n"
                  << "  6. 启用 / 禁用账号\n"
                  << "  7. 重置用户密码\n"
                  << "  8. 批量导入学生账号\n"
                  << "  9. 批量导入教师账号\n"
                  << " 10. 批量重置全部师生密码\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-10]: ", 0, 10);
        if (choice == 0) return;
        switch (choice) {
            case 1: runGuarded([&] { printAccountTable(); }); break;
            case 2: runGuarded([&] { addStudentFlow(); }); break;
            case 3: runGuarded([&] { addTeacherFlow(); }); break;
            case 4: runGuarded([&] { deleteStudentFlow(); }); break;
            case 5: runGuarded([&] { deleteTeacherFlow(); }); break;
            case 6: runGuarded([&] { toggleAccountFlow(); }); break;
            case 7: runGuarded([&] { resetPasswordFlow(); }); break;
            case 8: runGuarded([&] { batchImportStudents(); }); break;
            case 9: runGuarded([&] { batchImportTeachers(); }); break;
            case 10:
                runGuarded([&] {
                    util::showWarning(
                        "该操作会把全部学生密码重置为 123456，"
                        "全部教师密码重置为 teacher123。");
                    if (!util::readYesNo("确认批量重置全部师生密码？", false)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    if (!util::readYesNo("再次确认：立即重置全部密码？",
                                         false)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    system_.resetAllPasswords();
                    util::showSuccess(
                        "已批量重置全部学生和教师账号密码，请通知用户尽快修改。");
                });
                break;
            default: break;
        }
    }
}

void ConsoleUI::addStudentFlow() {
    util::clearScreen();
    util::showTitle("新增学生账号");
    std::string studentNo =
        util::readRequired("学号（登录账号，3-20 位字母/数字/下划线）: ",
                           "学号");
    std::string name = util::readRequired("姓名: ", "姓名");
    std::string gender = util::readGender();
    std::string gradeName =
        util::readRequired("年级（如 2023级）: ", "年级");
    std::string className = util::readRequired("班级（如 计算机2301）: ", "班级");
    std::string phone = util::readLine("联系方式（可留空）: ", true);
    std::string password =
        util::readPassword("初始密码（留空使用默认 123456）: ");
    if (password.empty()) password = "123456";

    std::cout << "\n学号：" << studentNo << "    姓名：" << name
              << "    性别：" << gender << "\n班级：" << className
              << "    年级：" << gradeName << "    联系方式："
              << displayPhone(phone) << "\n";
    if (!util::readYesNo("确认创建该学生账号？", true)) {
        util::showInfo("已取消。");
        return;
    }
    system_.addStudent(studentNo, name, gender, gradeName, className, phone,
                       password);
    util::showSuccess("学生账号创建成功：" + studentNo);
    if (password == "123456") {
        util::showInfo("初始密码为 123456，请提醒学生首次登录后修改。");
    }
}

void ConsoleUI::addTeacherFlow() {
    util::clearScreen();
    util::showTitle("新增教师账号");
    std::string teacherNo =
        util::readRequired("工号（登录账号，3-20 位字母/数字/下划线）: ",
                           "工号");
    std::string name = util::readRequired("姓名: ", "姓名");
    std::string managedClass =
        util::readRequired("管理班级（如 计算机2301）: ", "管理班级");
    std::string phone = util::readLine("联系方式（可留空）: ", true);
    std::string password =
        util::readPassword("初始密码（留空使用默认 teacher123）: ");
    if (password.empty()) password = "teacher123";

    std::cout << "\n工号：" << teacherNo << "    姓名：" << name
              << "    管理班级：" << managedClass << "\n联系方式："
              << displayPhone(phone) << "\n";
    if (!util::readYesNo("确认创建该教师账号？", true)) {
        util::showInfo("已取消。");
        return;
    }
    system_.addTeacher(teacherNo, name, managedClass, phone, password);
    util::showSuccess("教师账号创建成功：" + teacherNo);
    if (password == "teacher123") {
        util::showInfo("初始密码为 teacher123，请提醒教师首次登录后修改。");
    }
}

void ConsoleUI::batchImportStudents() {
    util::clearScreen();
    util::showTitle("批量导入学生账号");
    std::cout
        << "文件格式（每行一名学生，支持 |、逗号或制表符分隔）：\n"
        << "  学号|姓名|性别|年级|班级|联系方式|初始密码\n"
        << "说明：性别可填 男/女/其他 或 1/2/3；初始密码可留空（默认 123456）；\n"
        << "      以 # 开头的行会被忽略；首行表头会自动跳过。\n\n";
    auto path = selectImportFile();
    if (!path) return;

    std::vector<std::string> lines = storage::readLines(*path);
    int total = 0;
    int success = 0;
    int failed = 0;
    bool firstLine = true;
    std::vector<std::string> errors;

    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = util::trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> fields = splitImportRow(line);
        if (fields.empty()) continue;
        std::string firstCell = util::toLower(util::trim(fields[0]));
        if (firstLine) {
            firstLine = false;
            if (firstCell == "学号" || firstCell == "studentno" ||
                firstCell == "student_no" || firstCell == "studentid") {
                continue;
            }
        }
        ++total;
        if (fields.size() < 6) {
            errors.push_back(
                "第 " + std::to_string(i + 1) +
                " 行：字段不足，应为 学号|姓名|性别|年级|班级|联系方式[|初始密码]");
            ++failed;
            continue;
        }
        std::string studentNo = util::trim(fields[0]);
        std::string name = util::trim(fields[1]);
        std::string gender = normalizeGender(util::trim(fields[2]));
        std::string gradeName = util::trim(fields[3]);
        std::string className = util::trim(fields[4]);
        std::string phone = util::trim(fields[5]);
        std::string password =
            fields.size() >= 7 ? util::trim(fields[6]) : "";
        if (password.empty()) password = "123456";
        try {
            system_.addStudent(studentNo, name, gender, gradeName, className,
                               phone, password);
            ++success;
        } catch (const AppException& e) {
            errors.push_back("第 " + std::to_string(i + 1) + " 行：" +
                             e.what());
            ++failed;
        }
    }

    if (total == 0) {
        util::showWarning("文件中没有可导入的学生账号数据。");
        return;
    }
    if (!errors.empty()) {
        std::cout << "\n导入问题：\n";
        size_t limit = std::min<size_t>(errors.size(), 20);
        for (size_t i = 0; i < limit; ++i) {
            std::cout << "  " << errors[i] << "\n";
        }
        if (errors.size() > limit) {
            std::cout << "  ……其余 " << errors.size() - limit
                      << " 条已省略。\n";
        }
    }
    system_.logAction(
        "批量导入学生账号",
        "文件 " + *path + "，成功 " + std::to_string(success) + " 个，失败 " +
            std::to_string(failed) + " 个");
    std::cout << "\n批量导入结束：共 " << total << " 行，成功 " << success
              << " 个，失败 " << failed << " 个。\n";
    if (success > 0) {
        util::showInfo("未填写初始密码的账号使用默认密码 123456。");
    }
}

void ConsoleUI::batchImportTeachers() {
    util::clearScreen();
    util::showTitle("批量导入教师账号");
    std::cout
        << "文件格式（每行一名教师，支持 |、逗号或制表符分隔）：\n"
        << "  工号|姓名|管理班级|联系方式|初始密码\n"
        << "说明：联系方式与初始密码可留空（默认密码 teacher123）；\n"
        << "      以 # 开头的行会被忽略；首行表头会自动跳过。\n\n";
    auto path = selectImportFile();
    if (!path) return;

    std::vector<std::string> lines = storage::readLines(*path);
    int total = 0;
    int success = 0;
    int failed = 0;
    bool firstLine = true;
    std::vector<std::string> errors;

    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = util::trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> fields = splitImportRow(line);
        if (fields.empty()) continue;
        std::string firstCell = util::toLower(util::trim(fields[0]));
        if (firstLine) {
            firstLine = false;
            if (firstCell == "工号" || firstCell == "teacherno" ||
                firstCell == "teacher_no") {
                continue;
            }
        }
        ++total;
        if (fields.size() < 3) {
            errors.push_back(
                "第 " + std::to_string(i + 1) +
                " 行：字段不足，应为 工号|姓名|管理班级[|联系方式][|初始密码]");
            ++failed;
            continue;
        }
        std::string teacherNo = util::trim(fields[0]);
        std::string name = util::trim(fields[1]);
        std::string managedClass = util::trim(fields[2]);
        std::string phone = fields.size() >= 4 ? util::trim(fields[3]) : "";
        std::string password =
            fields.size() >= 5 ? util::trim(fields[4]) : "";
        if (password.empty()) password = "teacher123";
        try {
            system_.addTeacher(teacherNo, name, managedClass, phone,
                               password);
            ++success;
        } catch (const AppException& e) {
            errors.push_back("第 " + std::to_string(i + 1) + " 行：" +
                             e.what());
            ++failed;
        }
    }

    if (total == 0) {
        util::showWarning("文件中没有可导入的教师账号数据。");
        return;
    }
    if (!errors.empty()) {
        std::cout << "\n导入问题：\n";
        size_t limit = std::min<size_t>(errors.size(), 20);
        for (size_t i = 0; i < limit; ++i) {
            std::cout << "  " << errors[i] << "\n";
        }
        if (errors.size() > limit) {
            std::cout << "  ……其余 " << errors.size() - limit
                      << " 条已省略。\n";
        }
    }
    system_.logAction(
        "批量导入教师账号",
        "文件 " + *path + "，成功 " + std::to_string(success) + " 个，失败 " +
            std::to_string(failed) + " 个");
    std::cout << "\n批量导入结束：共 " << total << " 行，成功 " << success
              << " 个，失败 " << failed << " 个。\n";
    if (success > 0) {
        util::showInfo("未填写初始密码的账号使用默认密码 teacher123。");
    }
}

void ConsoleUI::deleteStudentFlow() {
    std::vector<Student> students = system_.allStudents();
    if (students.empty()) {
        util::showWarning("系统中没有学生账号。");
        return;
    }
    util::clearScreen();
    util::showTitle("删除学生账号");
    printStudentTable(students);
    auto studentNo = chooseStudentNo(students);
    if (!studentNo) return;
    const Student* student = system_.findStudent(*studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在");
    }
    std::cout << "\n即将删除学生：" << student->name() << "（" << *studentNo
              << "，班级 " << student->className() << "）\n"
              << "该学生的全部成绩将一并删除，此操作不可恢复。\n";
    if (!util::readYesNo("确认删除该学生账号？", false)) {
        util::showInfo("已取消删除。");
        return;
    }
    system_.removeStudent(*studentNo);
    util::showSuccess("学生账号及其成绩已删除：" + *studentNo);
}

void ConsoleUI::deleteTeacherFlow() {
    util::clearScreen();
    util::showTitle("删除教师账号");
    auto teacherNo = chooseTeacherNo();
    if (!teacherNo) return;
    const Teacher* teacher = system_.findTeacher(*teacherNo);
    if (teacher == nullptr) {
        throw ValidationException("教师不存在");
    }
    std::cout << "\n即将删除教师：" << teacher->name() << "（" << *teacherNo
              << "，管理班级 " << teacher->managedClass() << "）\n"
              << "删除账号不会删除该班学生及成绩。\n";
    if (!util::readYesNo("确认删除该教师账号？", false)) {
        util::showInfo("已取消删除。");
        return;
    }
    system_.removeTeacher(*teacherNo);
    util::showSuccess("教师账号已删除：" + *teacherNo);
}

void ConsoleUI::toggleAccountFlow() {
    util::clearScreen();
    util::showTitle("启用 / 禁用账号");
    std::string account = util::readLine(
        "请输入账号（学生学号或教师工号，直接回车取消）: ", true);
    if (account.empty()) return;
    const User* target = system_.findStudent(account);
    if (target == nullptr) target = system_.findTeacher(account);
    if (target == nullptr) target = system_.findAdmin(account);
    if (target == nullptr) {
        throw ValidationException("账号不存在：" + account);
    }
    if (target->role() == Role::Admin) {
        throw ValidationException("不允许禁用超级管理员账号");
    }
    std::cout << "\n账号：" << target->account() << "    姓名：" << target->name()
              << "    身份：" << target->roleDisplay()
              << "    当前状态：" << yesNoStatus(target->active()) << "\n";
    int choice = util::readInt("请选择：1 启用 / 2 禁用 / 0 取消: ", 0, 2);
    if (choice == 0) return;
    bool active = (choice == 1);
    if (!util::readYesNo(active ? "确认启用该账号？" : "确认禁用该账号？",
                         true)) {
        util::showInfo("已取消。");
        return;
    }
    system_.setAccountActive(account, active);
    util::showSuccess(active ? "账号已启用。" : "账号已禁用。");
}

void ConsoleUI::resetPasswordFlow() {
    util::clearScreen();
    util::showTitle("重置用户密码");
    std::string account = util::readLine(
        "请输入要重置密码的账号（学生学号或教师工号，直接回车取消）: ",
        true);
    if (account.empty()) return;
    std::string defaultPassword;
    if (system_.findStudent(account) != nullptr) {
        defaultPassword = "123456";
    } else if (system_.findTeacher(account) != nullptr) {
        defaultPassword = "teacher123";
    } else if (system_.findAdmin(account) != nullptr) {
        throw ValidationException("管理员账号请使用“修改密码”功能自行修改");
    } else {
        throw ValidationException("账号不存在：" + account);
    }

    std::string password = util::readPassword(
        "新密码（留空使用默认 " + defaultPassword + "）: ");
    if (password.empty()) password = defaultPassword;
    if (!util::readYesNo("确认重置该账号密码？", false)) {
        util::showInfo("已取消。");
        return;
    }
    system_.adminResetPassword(account, password);
    util::showSuccess("密码已重置。请通知用户尽快登录并修改密码。");
}

void ConsoleUI::adminStudents() {
    while (true) {
        util::clearScreen();
        util::showTitle("学生数据管理");
        std::cout << "  1. 查看 / 检索全部学生\n"
                  << "  2. 编辑学生信息（含班级调整）\n"
                  << "  3. 删除学生账号\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1: runGuarded([&] { viewAllStudents(); }); break;
            case 2:
                runGuarded([&] {
                    std::vector<Student> students = system_.allStudents();
                    util::clearScreen();
                    util::showTitle("编辑学生信息");
                    printStudentTable(students);
                    auto studentNo = chooseStudentNo(students);
                    if (!studentNo) return;
                    editStudentAdmin(*studentNo);
                });
                break;
            case 3: runGuarded([&] { deleteStudentFlow(); }); break;
            default: break;
        }
    }
}

void ConsoleUI::viewAllStudents() const {
    std::string keyword = util::readLine(
        "关键字（学号/姓名/班级/联系方式，直接回车显示全部）: ", true);
    std::vector<Student> students =
        filterStudents(system_.allStudents(), keyword);
    util::clearScreen();
    util::showTitle("学生信息列表");
    printStudentTable(students);
    std::cout << "\n共 " << students.size() << " 名学生。\n";
}

void ConsoleUI::editStudentAdmin(const std::string& studentNo) {
    const Student* student = system_.findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    util::clearScreen();
    util::showTitle("编辑学生信息 - " + student->name());
    std::cout << "学号：" << student->studentNo() << "（学号不可修改）\n\n";

    std::string name = util::readLine(
        "姓名 [" + student->name() + "]（回车保持不变）: ", true);
    if (name.empty()) name = student->name();

    int genderChoice = util::readInt(
        "性别（1 男 / 2 女 / 3 其他 / 0 保持不变）: ", 0, 3);
    std::string gender = student->gender();
    if (genderChoice == 1) gender = "男";
    if (genderChoice == 2) gender = "女";
    if (genderChoice == 3) gender = "其他";

    std::string gradeName = util::readLine(
        "年级 [" + student->gradeName() + "]（回车保持不变）: ", true);
    if (gradeName.empty()) gradeName = student->gradeName();

    std::string className = util::readLine(
        "班级 [" + student->className() + "]（回车保持不变）: ", true);
    if (className.empty()) className = student->className();

    std::string phone = util::readLine(
        "联系方式 [" + displayPhone(student->phone()) +
            "]（回车保持不变）: ",
        true);
    if (phone.empty()) phone = student->phone();

    std::cout << "\n修改后信息：\n"
              << "  姓名：" << name << "    性别：" << gender << "\n"
              << "  年级：" << gradeName << "    班级：" << className
              << "    联系方式：" << displayPhone(phone) << "\n";
    if (!util::readYesNo("确认保存修改？", true)) {
        util::showInfo("已取消修改。");
        return;
    }
    system_.adminUpdateStudent(studentNo, name, gender, gradeName, className,
                               phone);
    util::showSuccess("学生信息修改成功。");
}

void ConsoleUI::adminGrades() {
    while (true) {
        util::clearScreen();
        util::showTitle("成绩数据管理");
        std::cout << "  1. 查询学生成绩\n"
                  << "  2. 录入 / 修改成绩\n"
                  << "  3. 删除成绩\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1: runGuarded([&] { queryStudentGrades(); }); break;
            case 2:
                runGuarded([&] {
                    std::vector<Student> students = system_.allStudents();
                    util::clearScreen();
                    util::showTitle("录入 / 修改成绩");
                    printStudentTable(students);
                    auto studentNo = chooseStudentNo(students);
                    if (!studentNo) return;
                    auto subject = chooseSubject();
                    if (!subject) return;
                    auto current = system_.gradeOf(*studentNo, *subject);
                    std::cout << "\n当前成绩："
                              << (current ? util::formatDouble(*current, 1)
                                          : "未录入")
                              << "\n";
                    auto score = promptScore(
                        "请输入新成绩（0-100，直接回车取消）: ");
                    if (!score) return;
                    if (!util::readYesNo("确认提交？", true)) return;
                    system_.setGrade(*studentNo, *subject, *score);
                    util::showSuccess("成绩已保存。");
                });
                break;
            case 3:
                runGuarded([&] {
                    std::vector<Student> students = system_.allStudents();
                    util::clearScreen();
                    util::showTitle("删除成绩");
                    printStudentTable(students);
                    auto studentNo = chooseStudentNo(students);
                    if (!studentNo) return;
                    std::vector<Subject> graded;
                    for (const auto& subject : system_.allSubjects()) {
                        if (system_.gradeOf(*studentNo, subject.name)) {
                            graded.push_back(subject);
                        }
                    }
                    if (graded.empty()) {
                        util::showWarning("该学生暂无已录入成绩。");
                        return;
                    }
                    util::showTitle("请选择要删除的成绩");
                    for (size_t i = 0; i < graded.size(); ++i) {
                        std::cout << "  " << i + 1 << ". " << graded[i].name
                                  << "\n";
                    }
                    int index = util::readInt(
                        "请选择科目编号（0 取消）: ", 0,
                        static_cast<int>(graded.size()));
                    if (index == 0) return;
                    const std::string subject =
                        graded[static_cast<size_t>(index) - 1].name;
                    if (!util::readYesNo("确认删除该成绩？此操作不可恢复。",
                                         false)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    system_.deleteGrade(*studentNo, subject);
                    util::showSuccess("成绩已删除。");
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::queryStudentGrades() const {
    std::vector<Student> students = system_.allStudents();
    if (students.empty()) {
        util::showWarning("系统中没有学生。");
        return;
    }
    util::clearScreen();
    util::showTitle("查询学生成绩");
    printStudentTable(students);
    auto studentNo = chooseStudentNo(students);
    if (!studentNo) return;
    printStudentGrades(*studentNo);
}

void ConsoleUI::adminSubjects() {
    while (true) {
        util::clearScreen();
        util::showTitle("科目管理");
        std::cout << "  1. 查看科目列表\n"
                  << "  2. 新增科目\n"
                  << "  3. 删除科目\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    std::vector<Subject> subjects = system_.allSubjects();
                    util::clearScreen();
                    util::showTitle("科目列表");
                    for (size_t i = 0; i < subjects.size(); ++i) {
                        std::cout << "  " << i + 1 << ". "
                                  << subjects[i].name << "（学分 "
                                  << util::formatDouble(subjects[i].credit, 1)
                                  << "）\n";
                    }
                    if (subjects.empty()) {
                        std::cout << "（暂无科目）\n";
                    }
                });
                break;
            case 2: runGuarded([&] { addSubjectFlow(); }); break;
            case 3: runGuarded([&] { deleteSubjectFlow(); }); break;
            default: break;
        }
    }
}

void ConsoleUI::addSubjectFlow() {
    util::clearScreen();
    util::showTitle("新增科目");
    std::string name =
        util::readRequired("科目名称（如 数据结构）: ", "科目名称");
    double credit = 1.0;
    std::string creditText = util::readLine("学分 [1.0]（回车使用默认值）: ", true);
    if (!creditText.empty()) {
        if (!util::tryParseDouble(creditText, credit)) {
            throw ValidationException("学分必须是数字");
        }
    }
    system_.addSubject(name, credit);
    util::showSuccess("科目新增成功：" + name);
}

void ConsoleUI::deleteSubjectFlow() {
    auto subject = chooseSubject();
    if (!subject) return;
    util::showWarning("删除科目将同时删除该科目的全部成绩记录，且不可恢复。");
    if (!util::readYesNo("确认删除科目“" + *subject + "”？", false)) {
        util::showInfo("已取消。");
        return;
    }
    system_.removeSubject(*subject);
    util::showSuccess("科目已删除：" + *subject);
}

void ConsoleUI::adminClasses() {
    while (true) {
        util::clearScreen();
        util::showTitle("班级管理");
        std::cout << "  1. 查看班级概况\n"
                  << "  2. 分配 / 调整教师管理班级\n"
                  << "  3. 查看某班学生\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    std::vector<std::string> classes = system_.allClasses();
                    util::clearScreen();
                    util::showTitle("班级概况");
                    if (classes.empty()) {
                        util::showWarning("系统中暂无班级数据。");
                        return;
                    }
                    std::cout << util::padRight("班级", 24)
                              << util::padRight("班主任", 20)
                              << util::padLeft("学生人数", 10) << "\n";
                    util::showLine('-', 56);
                    for (const auto& className : classes) {
                        const Teacher* teacher =
                            system_.teacherOfClass(className);
                        std::vector<Student> students =
                            system_.studentsInClass(className);
                        std::cout << util::padRight(className, 24)
                                  << util::padRight(
                                         teacher ? teacher->name() + "（" +
                                                       teacher->teacherNo() + "）"
                                                 : "未分配",
                                         20)
                                  << util::padLeft(
                                         std::to_string(students.size()), 10)
                                  << "\n";
                    }
                });
                break;
            case 2:
                runGuarded([&] {
                    util::clearScreen();
                    util::showTitle("分配教师管理班级");
                    auto teacherNo = chooseTeacherNo();
                    if (!teacherNo) return;
                    std::vector<std::string> classes = system_.allClasses();
                    std::cout << "\n现有班级：";
                    if (classes.empty()) {
                        std::cout << "（暂无）";
                    } else {
                        for (size_t i = 0; i < classes.size(); ++i) {
                            if (i > 0) std::cout << "、";
                            std::cout << classes[i];
                        }
                    }
                    std::cout << "\n";
                    std::string className = util::readRequired(
                        "请输入该教师负责的班级名称: ", "班级名称");
                    if (!util::readYesNo("确认将该班级分配给该教师？", true)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    system_.assignTeacherClass(*teacherNo, className);
                    util::showSuccess("班级分配成功。");
                });
                break;
            case 3:
                runGuarded([&] {
                    auto className = chooseClass();
                    if (!className) return;
                    std::vector<Student> students =
                        system_.studentsInClass(*className);
                    util::clearScreen();
                    util::showTitle("班级学生 - " + *className);
                    printStudentTable(students);
                    std::cout << "\n共 " << students.size() << " 名学生。\n";
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::adminStatistics() {
    auto className = chooseClass();
    if (!className) return;
    while (true) {
        util::clearScreen();
        util::showTitle("班级统计与可视化 - " + *className);
        std::cout << "  1. 查看班级学业统计\n"
                  << "  2. 查看班级排名\n"
                  << "  3. 生成可视化分析报告（HTML）\n"
                  << "  4. 导出班级学生信息表\n"
                  << "  5. 导出班级全科成绩单\n"
                  << "  6. 导出班级排名表\n"
                  << "  7. 导出班级统计报表\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-7]: ", 0, 7);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    report::printClassStatistics(system_, *className);
                });
                break;
            case 2:
                runGuarded([&] {
                    auto rankingChoice = askRankingChoice();
                    if (!rankingChoice) return;
                    report::printClassRanking(
                        system_, *className, rankingChoice->sort,
                        rankingChoice->subject, rankingChoice->ascending);
                });
                break;
            case 3:
                runGuarded([&] {
                    report::VisualResult result =
                        report::exportClassVisualReport(system_, *className);
                    system_.logAction("生成可视化分析报告",
                                      result.htmlPath);
                    util::showSuccess("可视化分析报告已生成：");
                    std::cout << "  HTML 报告：" << result.htmlPath << "\n"
                              << "  统计 TXT：" << result.textPath << "\n";
                    maybeOpen(result.htmlPath, "可视化报告");
                });
                break;
            case 4:
                runGuarded([&] {
                    std::string path =
                        report::exportClassRoster(system_, *className);
                    system_.logAction("导出班级数据", "学生信息表 " + path);
                    util::showSuccess("班级学生信息表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 5:
                runGuarded([&] {
                    std::string path =
                        report::exportClassGrades(system_, *className);
                    system_.logAction("导出班级数据", "全科成绩单 " + path);
                    util::showSuccess("班级全科成绩单已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 6:
                runGuarded([&] {
                    auto rankingChoice = askRankingChoice();
                    if (!rankingChoice) return;
                    std::string path = report::exportClassRanking(
                        system_, *className, rankingChoice->sort,
                        rankingChoice->subject, rankingChoice->ascending);
                    system_.logAction("导出班级数据", "排名表 " + path);
                    util::showSuccess("班级排名表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 7:
                runGuarded([&] {
                    std::string path =
                        report::exportClassStatistics(system_, *className);
                    system_.logAction("导出班级数据", "统计报表 " + path);
                    util::showSuccess("统计报表已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::adminBackups() {
    while (true) {
        util::clearScreen();
        util::showTitle("数据备份与恢复");
        std::cout << "  1. 创建数据备份\n"
                  << "  2. 查看备份列表\n"
                  << "  3. 恢复数据备份\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    std::string path = system_.createBackup();
                    util::showSuccess("数据备份已创建：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 2:
                runGuarded([&] {
                    std::vector<std::string> backups = system_.listBackups();
                    util::clearScreen();
                    util::showTitle("备份列表");
                    if (backups.empty()) {
                        util::showInfo("暂无备份记录。");
                        return;
                    }
                    for (size_t i = 0; i < backups.size(); ++i) {
                        std::cout << "  " << i + 1 << ". " << backups[i]
                                  << "\n";
                    }
                    std::cout << "\n备份目录："
                              << system_.backupDir() << "\n";
                });
                break;
            case 3:
                runGuarded([&] {
                    std::vector<std::string> backups = system_.listBackups();
                    util::clearScreen();
                    util::showTitle("恢复数据备份");
                    if (backups.empty()) {
                        util::showWarning("暂无可用备份。");
                        return;
                    }
                    for (size_t i = 0; i < backups.size(); ++i) {
                        std::cout << "  " << i + 1 << ". " << backups[i]
                                  << "\n";
                    }
                    int index = util::readInt(
                        "请选择要恢复的备份编号（0 取消）: ", 0,
                        static_cast<int>(backups.size()));
                    if (index == 0) return;
                    util::showWarning(
                        "恢复操作将覆盖当前全部数据，系统会自动创建一份安全备份。");
                    if (!util::readYesNo("确认恢复该备份？", false)) {
                        util::showInfo("已取消恢复。");
                        return;
                    }
                    system_.restoreBackup(
                        backups[static_cast<size_t>(index) - 1]);
                    util::showSuccess("数据恢复完成。");
                });
                break;
            default:
                break;
        }
    }
}

void ConsoleUI::adminLogs() {
    while (true) {
        util::clearScreen();
        util::showTitle("操作日志管理");
        std::cout << "  1. 查询操作日志\n"
                  << "  2. 导出操作日志\n"
                  << "  3. 清空操作日志\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-3]: ", 0, 3);
        if (choice == 0) return;
        switch (choice) {
            case 1:
                runGuarded([&] {
                    std::string keyword = util::readLine(
                        "关键字（操作/详情/账号，直接回车为全部）: ", true);
                    std::string account = util::readLine(
                        "账号筛选（直接回车为全部）: ", true);
                    std::string date = util::readLine(
                        "日期筛选 YYYY-MM-DD（直接回车为全部）: ", true);
                    std::vector<LogEntry> entries =
                        system_.searchVisibleLogs(keyword, account, date);
                    util::clearScreen();
                    util::showTitle("操作日志查询结果");
                    printLogs(entries);
                    if (!entries.empty() &&
                        util::readYesNo("\n是否导出当前结果？", false)) {
                        std::string path = report::exportLogs(
                            system_, entries, "admin_query");
                        system_.logAction("导出操作日志", path);
                        util::showSuccess("日志已导出：");
                        std::cout << "  " << path << "\n";
                    }
                });
                break;
            case 2:
                runGuarded([&] {
                    std::string keyword = util::readLine(
                        "关键字（操作/详情/账号，直接回车为全部）: ", true);
                    std::string account = util::readLine(
                        "账号筛选（直接回车为全部）: ", true);
                    std::string date = util::readLine(
                        "日期筛选 YYYY-MM-DD（直接回车为全部）: ", true);
                    std::vector<LogEntry> entries =
                        system_.searchVisibleLogs(keyword, account, date);
                    if (entries.empty()) {
                        util::showWarning("没有符合条件的日志记录。");
                        return;
                    }
                    std::string path =
                        report::exportLogs(system_, entries, "admin_export");
                    system_.logAction("导出操作日志", path);
                    util::showSuccess("操作日志已导出：");
                    std::cout << "  " << path << "\n";
                });
                break;
            case 3:
                runGuarded([&] {
                    util::showWarning(
                        "清空后历史操作日志将无法恢复（清空行为本身会被记录）。");
                    if (!util::readYesNo("确认清空全部操作日志？", false)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    if (!util::readYesNo(
                            "再次确认：是否清空全部操作日志？", false)) {
                        util::showInfo("已取消。");
                        return;
                    }
                    system_.clearLogs();
                    util::showSuccess("操作日志已清空。");
                });
                break;
            default:
                break;
        }
    }
}

}
