#include "ConsoleUI.h"

#include "ConsoleUIHelpers.h"
#include "Report.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <iostream>

namespace sgs {

using ui::displayPhone;
using ui::promptScore;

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
              << "  字段可用英文双引号包裹，引号内可包含分隔符（\"\" 表示一个引号）。\n"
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
                  << "  5. 导出班级成绩 CSV（可直接再导入）\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-5]: ", 0, 5);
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
            case 5:
                runGuarded([&] {
                    std::string path =
                        report::exportClassGradesCsv(system_, className);
                    system_.logAction("导出班级数据", "成绩 CSV " + path);
                    util::showSuccess("班级成绩 CSV 已导出：");
                    std::cout << "  " << path << "\n";
                    util::showInfo(
                        "该 CSV 可直接放入 import/ 目录作为矩阵格式文件重新导入。");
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


}
