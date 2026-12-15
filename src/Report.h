#pragma once

#include "GradeSystem.h"

namespace sgs {
namespace report {

struct VisualResult {
    std::string htmlPath;
    std::string textPath;
};

void printClassStatistics(const GradeSystem& system,
                          const std::string& className);
void printClassRanking(const GradeSystem& system,
                       const std::string& className, RankSort sort,
                       const std::string& subject = "",
                       bool ascending = false);
void printDistribution(const std::vector<ScoreDistribution>& distribution,
                       const std::string& title);

std::string exportStudentReport(const GradeSystem& system,
                                const std::string& studentNo,
                                const std::string& onlySubject = "");
std::string exportClassRoster(const GradeSystem& system,
                              const std::string& className);
std::string exportClassGrades(const GradeSystem& system,
                              const std::string& className);
// 导出班级成绩为 CSV（矩阵格式，带 UTF-8 BOM，可直接用于批量导入）
std::string exportClassGradesCsv(const GradeSystem& system,
                                 const std::string& className);
std::string exportClassRanking(const GradeSystem& system,
                               const std::string& className, RankSort sort,
                               const std::string& subject = "",
                               bool ascending = false);
std::string exportClassStatistics(const GradeSystem& system,
                                  const std::string& className);
std::string exportLogs(const GradeSystem& system,
                       const std::vector<LogEntry>& entries,
                       const std::string& tag);

VisualResult exportClassVisualReport(const GradeSystem& system,
                                     const std::string& className);

}
}
