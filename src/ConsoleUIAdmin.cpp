#include "ConsoleUI.h"

#include "ConsoleUIHelpers.h"
#include "Report.h"
#include "parse.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <iostream>

namespace sgs {

using ui::displayPhone;
using ui::filterStudents;
using ui::normalizeGender;
using ui::promptScore;
using ui::yesNoStatus;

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
                  << " 11. 修改学生学号（级联更新成绩/登录记录/日志）\n"
                  << " 12. 修改教师工号（级联更新登录记录/日志）\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-12]: ", 0, 12);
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
            case 11: runGuarded([&] { changeStudentNoFlow(); }); break;
            case 12: runGuarded([&] { changeTeacherNoFlow(); }); break;
            default: break;
        }
    }
}

void ConsoleUI::changeStudentNoFlow() {
    util::clearScreen();
    util::showTitle("修改学生学号");
    std::cout << "说明：学号即学生的登录账号。修改后，该学生的成绩、登录记录\n"
              << "      和操作日志会一并迁移到新学号，原学号不再可用。\n\n";
    std::vector<Student> students = system_.allStudents();
    if (students.empty()) {
        util::showWarning("当前没有学生账号。");
        return;
    }
    std::string keyword =
        util::readLine("输入学号或姓名关键字筛选（直接回车列出全部）: ", true);
    std::vector<Student> matched = filterStudents(students, keyword);
    if (matched.empty()) {
        util::showWarning("未找到匹配的学生。");
        return;
    }
    printStudentTable(matched);
    auto studentNo = chooseStudentNo(matched);
    if (!studentNo) {
        util::showInfo("已取消。");
        return;
    }
    const Student* student = system_.findStudent(*studentNo);
    if (student == nullptr) return;

    std::cout << "\n当前学生：" << student->studentNo() << "（"
              << student->name() << "，" << student->className() << "）\n";
    std::string newNo = util::readLine(
        "请输入新学号（3-20 位字母、数字或下划线，直接回车取消）: ", true);
    if (util::trim(newNo).empty()) {
        util::showInfo("已取消。");
        return;
    }
    if (!util::readYesNo("确认将 " + student->studentNo() + "（" +
                             student->name() + "）的学号改为 " +
                             util::trim(newNo) + "？",
                         false)) {
        util::showInfo("已取消。");
        return;
    }
    system_.changeStudentNo(*studentNo, newNo);
    util::showSuccess("学号已修改：" + *studentNo + " → " + util::trim(newNo));
    util::showInfo("该学生请使用新学号登录，原学号已失效。");
    util::pause();
}

void ConsoleUI::changeTeacherNoFlow() {
    util::clearScreen();
    util::showTitle("修改教师工号");
    std::cout << "说明：工号即教师的登录账号。修改后，该教师的登录记录\n"
              << "      和操作日志会一并迁移到新工号，原工号不再可用；\n"
              << "      其管理班级保持不变。\n\n";
    auto teacherNo = chooseTeacherNo();
    if (!teacherNo) {
        util::showInfo("已取消。");
        return;
    }
    const Teacher* teacher = system_.findTeacher(*teacherNo);
    if (teacher == nullptr) return;

    std::cout << "\n当前教师：" << teacher->teacherNo() << "（"
              << teacher->name() << "，管理班级 "
              << (teacher->managedClass().empty() ? "未分配"
                                                  : teacher->managedClass())
              << "）\n";
    std::string newNo = util::readLine(
        "请输入新工号（3-20 位字母、数字或下划线，直接回车取消）: ", true);
    if (util::trim(newNo).empty()) {
        util::showInfo("已取消。");
        return;
    }
    if (!util::readYesNo("确认将 " + teacher->teacherNo() + "（" +
                             teacher->name() + "）的工号改为 " +
                             util::trim(newNo) + "？",
                         false)) {
        util::showInfo("已取消。");
        return;
    }
    system_.changeTeacherNo(*teacherNo, newNo);
    util::showSuccess("工号已修改：" + *teacherNo + " → " + util::trim(newNo));
    util::showInfo("该教师请使用新工号登录，原工号已失效；管理班级保持不变。");
    util::pause();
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
    bool firstLine = true;
    std::vector<StudentRegistration> rows;
    std::vector<int> lineNos;
    // (文件行号, 错误信息)，最后按行号排序输出
    std::vector<std::pair<int, std::string>> errors;

    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = util::trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> fields = parse::splitRow(line);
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
        const int lineNo = static_cast<int>(i + 1);
        if (fields.size() < 6) {
            errors.emplace_back(
                lineNo,
                "字段不足，应为 学号|姓名|性别|年级|班级|联系方式[|初始密码]");
            continue;
        }
        StudentRegistration reg;
        reg.studentNo = util::trim(fields[0]);
        reg.name = util::trim(fields[1]);
        reg.gender = normalizeGender(util::trim(fields[2]));
        reg.gradeName = util::trim(fields[3]);
        reg.className = util::trim(fields[4]);
        reg.phone = util::trim(fields[5]);
        reg.password = fields.size() >= 7 ? util::trim(fields[6]) : "";
        if (reg.password.empty()) reg.password = "123456";
        rows.push_back(std::move(reg));
        lineNos.push_back(lineNo);
    }

    if (total == 0) {
        util::showWarning("文件中没有可导入的学生账号数据。");
        return;
    }

    // 整批校验并导入，合法账号一次性落盘；失败行逐条报告
    std::vector<std::pair<size_t, std::string>> failures;
    int success = system_.addStudentsBatch(rows, failures);
    for (const auto& failure : failures) {
        errors.emplace_back(lineNos[failure.first], failure.second);
    }
    std::sort(errors.begin(), errors.end());
    int failed = static_cast<int>(errors.size());

    if (!errors.empty()) {
        std::cout << "\n导入问题：\n";
        size_t limit = std::min<size_t>(errors.size(), 20);
        for (size_t i = 0; i < limit; ++i) {
            std::cout << "  第 " << errors[i].first << " 行："
                      << errors[i].second << "\n";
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
    bool firstLine = true;
    std::vector<TeacherRegistration> rows;
    std::vector<int> lineNos;
    // (文件行号, 错误信息)，最后按行号排序输出
    std::vector<std::pair<int, std::string>> errors;

    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = util::trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> fields = parse::splitRow(line);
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
        const int lineNo = static_cast<int>(i + 1);
        if (fields.size() < 3) {
            errors.emplace_back(
                lineNo,
                "字段不足，应为 工号|姓名|管理班级[|联系方式][|初始密码]");
            continue;
        }
        TeacherRegistration reg;
        reg.teacherNo = util::trim(fields[0]);
        reg.name = util::trim(fields[1]);
        reg.managedClass = util::trim(fields[2]);
        reg.phone = fields.size() >= 4 ? util::trim(fields[3]) : "";
        reg.password = fields.size() >= 5 ? util::trim(fields[4]) : "";
        if (reg.password.empty()) reg.password = "teacher123";
        rows.push_back(std::move(reg));
        lineNos.push_back(lineNo);
    }

    if (total == 0) {
        util::showWarning("文件中没有可导入的教师账号数据。");
        return;
    }

    // 整批校验并导入，合法账号一次性落盘；失败行逐条报告
    std::vector<std::pair<size_t, std::string>> failures;
    int success = system_.addTeachersBatch(rows, failures);
    for (const auto& failure : failures) {
        errors.emplace_back(lineNos[failure.first], failure.second);
    }
    std::sort(errors.begin(), errors.end());
    int failed = static_cast<int>(errors.size());

    if (!errors.empty()) {
        std::cout << "\n导入问题：\n";
        size_t limit = std::min<size_t>(errors.size(), 20);
        for (size_t i = 0; i < limit; ++i) {
            std::cout << "  第 " << errors[i].first << " 行："
                      << errors[i].second << "\n";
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
                  << "  8. 导出班级成绩 CSV（可直接再导入）\n"
                  << "  0. 返回\n\n";
        int choice = util::readInt("请选择 [0-8]: ", 0, 8);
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
            case 8:
                runGuarded([&] {
                    std::string path =
                        report::exportClassGradesCsv(system_, *className);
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
