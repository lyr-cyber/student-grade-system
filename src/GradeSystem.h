#pragma once

#include "common.h"
#include "logger.h"
#include "models.h"
#include "statistics.h"

namespace sgs {

class GradeSystem {
public:
    explicit GradeSystem(std::string baseDir = ".");

    void initialize();
    void shutdown();

    const User* login(const std::string& account, const std::string& password);
    void logout();
    bool isLoggedIn() const;
    const User* currentUser() const;
    Role currentRole() const { return sessionRole_; }
    std::string currentAccount() const { return sessionAccount_; }

    void changeOwnPassword(const std::string& oldPassword,
                           const std::string& newPassword);
    void adminResetPassword(const std::string& account,
                            const std::string& newPassword);
    void resetAllPasswords();

    const Student* findStudent(const std::string& studentNo) const;
    const Teacher* findTeacher(const std::string& teacherNo) const;
    const Admin* findAdmin(const std::string& account) const;
    const Teacher* teacherOfClass(const std::string& className) const;

    std::vector<Student> allStudents() const;
    std::vector<Teacher> allTeachers() const;
    std::vector<Admin> allAdmins() const;
    std::vector<Subject> allSubjects() const;
    std::vector<std::string> allClasses() const;

    std::vector<Student> studentsInClass(const std::string& className,
                                         const std::string& keyword = "") const;
    std::vector<std::pair<Subject, std::optional<double>>> gradesOf(
        const std::string& studentNo) const;
    std::optional<double> gradeOf(const std::string& studentNo,
                                  const std::string& subject) const;

    std::vector<LoginRecord> loginHistory(const std::string& account) const;
    std::vector<LogEntry> searchVisibleLogs(const std::string& keyword,
                                            const std::string& account,
                                            const std::string& date) const;
    void clearLogs();
    void logAction(const std::string& action, const std::string& detail);

    ClassDataset datasetOfClass(const std::string& className) const;
    ClassStatistics classStatistics(const std::string& className) const;
    std::vector<RankRow> classRanking(const std::string& className,
                                      RankSort sort,
                                      const std::string& subject = "",
                                      bool ascending = false) const;
    std::vector<ScoreDistribution> classDistribution(
        const std::string& className) const;
    StudentSummary summarizeStudent(const std::string& studentNo) const;

    void teacherUpdateStudent(const std::string& studentNo,
                              const std::string& name,
                              const std::string& gender,
                              const std::string& phone);
    void setGrade(const std::string& studentNo, const std::string& subject,
                  double score);
    ImportResult importGrades(const std::string& filePath,
                              bool applyValidOnly);

    void addStudent(const std::string& studentNo, const std::string& name,
                    const std::string& gender, const std::string& gradeName,
                    const std::string& className, const std::string& phone,
                    const std::string& password);
    void addTeacher(const std::string& teacherNo, const std::string& name,
                    const std::string& managedClass, const std::string& phone,
                    const std::string& password);
    // 批量新增学生/教师账号：逐条校验并加入内存，整批只写一次 users.txt
    // （避免逐条保存造成 N 次全量重写，磁盘写入量由 O(N²) 降为 O(N)）。
    // 返回成功新增的数量；失败条目以 (输入下标, 错误信息) 追加到 failures。
    int addStudentsBatch(const std::vector<StudentRegistration>& rows,
                         std::vector<std::pair<size_t, std::string>>& failures);
    int addTeachersBatch(const std::vector<TeacherRegistration>& rows,
                         std::vector<std::pair<size_t, std::string>>& failures);
    void removeStudent(const std::string& studentNo);
    void removeTeacher(const std::string& teacherNo);
    void setAccountActive(const std::string& account, bool active);
    void adminUpdateStudent(const std::string& studentNo,
                            const std::string& name,
                            const std::string& gender,
                            const std::string& gradeName,
                            const std::string& className,
                            const std::string& phone);
    // 修改学生学号（登录账号），并级联更新成绩、登录记录与操作日志
    void changeStudentNo(const std::string& oldStudentNo,
                         const std::string& newStudentNo);
    // 修改教师工号（登录账号），并级联更新登录记录与操作日志
    void changeTeacherNo(const std::string& oldTeacherNo,
                         const std::string& newTeacherNo);
    void adminUpdateTeacher(const std::string& teacherNo,
                            const std::string& name,
                            const std::string& managedClass,
                            const std::string& phone);
    void assignTeacherClass(const std::string& teacherNo,
                            const std::string& className);
    void addSubject(const std::string& name, double credit);
    void removeSubject(const std::string& name);
    void deleteGrade(const std::string& studentNo,
                     const std::string& subject);

    std::string createBackup();
    std::vector<std::string> listBackups() const;
    void restoreBackup(const std::string& backupName);

    const std::string& baseDir() const { return baseDir_; }
    std::string dataDir() const { return dataDir_; }
    std::string exportDir() const { return exportDir_; }
    std::string reportDir() const { return reportDir_; }
    std::string importDir() const { return importDir_; }
    std::string backupDir() const { return backupDir_; }
    std::string logFilePath() const { return dataDir_ + "/operation.log"; }
    std::string sanitizeForFile(const std::string& text) const;

private:
    const User* findAnyUser(const std::string& account) const;
    const Admin& requireAdmin() const;
    const Teacher& requireTeacher() const;
    const Student& requireStudent() const;
    void requireLoggedIn() const;
    bool canViewStudent(const std::string& studentNo) const;
    void requireCanViewStudent(const std::string& studentNo) const;

    Student* findStudentMutable(const std::string& studentNo);
    Teacher* findTeacherMutable(const std::string& teacherNo);
    // 校验一条账号注册信息并构造模型对象（不做落盘），供新增与批量导入共用
    Student prepareStudent(const StudentRegistration& reg);
    Teacher prepareTeacher(const TeacherRegistration& reg);
    const Subject* findSubject(const std::string& name) const;
    ClassDataset buildDataset(const std::string& className) const;

    void loadAll();
    void loadUsers();
    void loadSubjects();
    void loadGrades();
    void loadLoginRecords();
    void saveAll();
    void saveUsers() const;
    void saveSubjects() const;
    void saveGrades() const;
    void saveLoginRecords() const;
    void seedDemo();
    void createSampleImportFile();

    void recordLoginAttempt(const std::string& account, Role role,
                            bool success);
    std::string uniqueBackupName(const std::string& prefix) const;
    void copyDataFilesTo(const std::string& targetDir) const;

    std::string baseDir_;
    std::string dataDir_;
    std::string exportDir_;
    std::string reportDir_;
    std::string importDir_;
    std::string backupDir_;

    std::vector<Student> students_;
    std::vector<Teacher> teachers_;
    std::vector<Admin> admins_;
    std::vector<Subject> subjects_;
    GradeMap grades_;
    std::vector<LoginRecord> loginRecords_;
    OperationLog operationLog_;

    std::string sessionAccount_;
    Role sessionRole_ = Role::Unknown;
};

}
