#include "GradeSystem.h"

#include "GradeSystemInternal.h"
#include "utils.h"

#include <algorithm>
#include <set>

namespace sgs {

using detail::describeClass;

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

}
