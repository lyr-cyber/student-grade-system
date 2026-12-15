#include "ConsoleUI.h"

#include "ConsoleUIHelpers.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace sgs {

using ui::displayPhone;
using ui::rankOrDash;
using ui::yesNoStatus;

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



}
