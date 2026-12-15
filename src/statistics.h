#pragma once

#include "models.h"

namespace sgs {

enum class RankSort { ByTotal, ByAverage, BySubject };

struct ClassDataset {
    std::string className;
    std::vector<Student> students;
    std::vector<Subject> subjects;
    GradeMap grades;
};

struct ScoreDistribution {
    std::string label;
    std::string range;
    int count = 0;
    double percent = 0.0;
};

struct SubjectStat {
    std::string subject;
    double credit = 1.0;
    int graded = 0;
    int missing = 0;
    double average = 0.0;
    double highest = 0.0;
    double lowest = 0.0;
    int passCount = 0;
    int failCount = 0;
    double passRate = 0.0;
    double median = 0.0;         // 中位数
    double stdDev = 0.0;         // 总体标准差（衡量离散程度）
    int excellentCount = 0;      // 90 分及以上人数
    double excellentRate = 0.0;  // 优秀率（%）
};

struct ClassStatistics {
    std::string className;
    int studentCount = 0;
    int gradedStudentCount = 0;
    std::vector<SubjectStat> subjects;
    double overallAverage = 0.0;
    double overallHighest = 0.0;
    double overallLowest = 0.0;
    int overallGraded = 0;
    int overallPass = 0;
    int overallFail = 0;
    double overallPassRate = 0.0;
    int overallExcellent = 0;       // 全班 90 分及以上成绩条数
    double overallExcellentRate = 0.0;
    double averageOfStudentTotals = 0.0;
    std::vector<ScoreDistribution> distribution;
};

struct RankRow {
    int rank = 0;
    std::string studentNo;
    std::string name;
    int gradedCount = 0;
    double total = 0.0;
    double average = 0.0;
    double gpa = 0.0;
    std::vector<std::optional<double>> scores;
};

struct SubjectPosition {
    std::string subject;
    double credit = 1.0;
    std::optional<double> score;
    int rank = 0;
    int gradedCount = 0;
    double classAverage = 0.0;
};

struct StudentSummary {
    std::string studentNo;
    std::string name;
    std::string className;
    int classSize = 0;
    int gradedCount = 0;
    double total = 0.0;
    double average = 0.0;
    double gpa = 0.0;
    int totalRank = 0;
    int averageRank = 0;
    std::vector<SubjectPosition> subjects;
};

double gradePoint(double score);
std::string gradeLevel(double score);
double computeGpa(const ClassDataset& dataset, const std::string& studentNo);

ClassStatistics computeClassStatistics(const ClassDataset& dataset);
std::vector<RankRow> computeClassRanking(const ClassDataset& dataset,
                                         RankSort sort,
                                         const std::string& subject = "",
                                         bool ascending = false);
std::vector<ScoreDistribution> computeScoreDistribution(
    const ClassDataset& dataset);
StudentSummary computeStudentSummary(const ClassDataset& dataset,
                                     const std::string& studentNo);

}
