#include "ConsoleUI.h"

#include "ConsoleUIHelpers.h"
#include "Report.h"
#include "utils.h"

#include <iostream>

namespace sgs {

using ui::displayPhone;
using ui::rankOrDash;
using ui::yesNoStatus;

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


}
