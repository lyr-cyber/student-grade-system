#pragma once

#include "GradeSystem.h"

#include <functional>

namespace sgs {

class ConsoleUI {
public:
    explicit ConsoleUI(GradeSystem& system) : system_(system) {}

    void run();

private:
    struct RankingChoice {
        RankSort sort = RankSort::ByTotal;
        std::string subject;
        bool ascending = false;
    };

    bool mainMenu();
    void showSystemInfo() const;
    void loginFlow();
    void studentMenu(const std::string& account);
    void teacherMenu(const std::string& account);
    void adminMenu(const std::string& account);

    void runGuarded(const std::function<void()>& action);
    void changePasswordFlow();
    std::string teacherClass(const std::string& account) const;
    void printStudentTable(const std::vector<Student>& students) const;
    void printTeacherTable(const std::vector<Teacher>& teachers) const;
    void printAccountTable() const;
    void printStudentGrades(const std::string& studentNo) const;
    void printLogs(const std::vector<LogEntry>& entries) const;
    void printLoginRecords(const std::vector<LoginRecord>& records) const;
    std::optional<std::string> chooseStudentNo(
        const std::vector<Student>& students) const;
    std::optional<std::string> chooseSubject() const;
    std::optional<std::string> chooseClass() const;
    std::optional<std::string> chooseTeacherNo() const;
    std::optional<std::string> selectImportFile() const;
    std::optional<RankingChoice> askRankingChoice() const;
    bool openFile(const std::string& path) const;
    void maybeOpen(const std::string& path, const std::string& label) const;

    void studentProfile(const std::string& account) const;
    void studentRanking(const std::string& account) const;
    void studentLoginHistory(const std::string& account) const;
    void studentExport(const std::string& account);

    void teacherStudents(const std::string& account) const;
    void teacherEditStudent(const std::string& account);
    void teacherEnterGrade(const std::string& account);
    void teacherImportGrades(const std::string& account);
    void teacherRankingMenu(const std::string& account);
    void teacherStatistics(const std::string& account);
    void teacherVisualReport(const std::string& account);
    void teacherExportMenu(const std::string& account);
    void teacherLogs(const std::string& account);

    void adminAccounts();
    void changeStudentNoFlow();
    void changeTeacherNoFlow();
    void adminStudents();
    void adminGrades();
    void adminSubjects();
    void adminClasses();
    void adminStatistics();
    void adminBackups();
    void adminLogs();

    void addStudentFlow();
    void addTeacherFlow();
    void batchImportStudents();
    void batchImportTeachers();
    void deleteStudentFlow();
    void deleteTeacherFlow();
    void toggleAccountFlow();
    void resetPasswordFlow();
    void editStudentAdmin(const std::string& account);
    void viewAllStudents() const;
    void queryStudentGrades() const;
    void addSubjectFlow();
    void deleteSubjectFlow();

    GradeSystem& system_;
};

}
