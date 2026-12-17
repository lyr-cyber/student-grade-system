#include "GradeSystem.h"

#include "GradeSystemInternal.h"
#include "utils.h"

#include <algorithm>

namespace sgs {

using detail::describeClass;

namespace {

bool isGenderValue(const std::string& gender) {
    return gender == "男" || gender == "女" || gender == "其他";
}

}  // namespace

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

void GradeSystem::changeTeacherNo(const std::string& oldTeacherNoIn,
                                  const std::string& newTeacherNoIn) {
    requireAdmin();
    const std::string oldNo = util::trim(oldTeacherNoIn);
    const std::string newNo = util::trim(newTeacherNoIn);
    Teacher* teacher = findTeacherMutable(oldNo);
    if (teacher == nullptr) {
        throw ValidationException("教师不存在：" + oldNo);
    }
    if (newNo == oldNo) {
        throw ValidationException("新工号与原工号相同");
    }
    if (!util::isValidAccount(newNo)) {
        throw ValidationException("工号需为 3-20 位字母、数字或下划线");
    }
    if (findAnyUser(newNo) != nullptr) {
        throw ValidationException("账号已存在：" + newNo);
    }

    const std::string name = teacher->name();

    // 1) 登录记录：账号列同步改为新工号
    int movedLogins = 0;
    for (auto& record : loginRecords_) {
        if (record.account == oldNo) {
            record.account = newNo;
            ++movedLogins;
        }
    }

    // 2) 账号本身与持久化文件（管理班级按班级名关联，不涉及工号，无需变更）
    teacher->setAccount(newNo);
    saveUsers();
    saveLoginRecords();

    // 3) 操作日志：历史条目改挂到新工号，并记录本次修改
    operationLog_.renameAccount(oldNo, newNo);
    logAction("修改工号", "教师 " + oldNo + "（" + name + "）工号改为 " +
                              newNo + "，同步迁移登录记录 " +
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

}
