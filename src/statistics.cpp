#include "statistics.h"

#include <algorithm>
#include <cmath>

namespace sgs {

static bool nearlyEqual(double a, double b) {
    return std::fabs(a - b) < 1e-6;
}

static const Student* findStudent(const ClassDataset& dataset,
                                  const std::string& studentNo) {
    for (const auto& student : dataset.students) {
        if (student.studentNo() == studentNo) return &student;
    }
    return nullptr;
}

static int subjectIndex(const ClassDataset& dataset,
                        const std::string& subject) {
    for (size_t i = 0; i < dataset.subjects.size(); ++i) {
        if (dataset.subjects[i].name == subject) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

static std::optional<double> gradeOf(const ClassDataset& dataset,
                                     const std::string& studentNo,
                                     const std::string& subject) {
    auto it = dataset.grades.find({studentNo, subject});
    if (it == dataset.grades.end()) return std::nullopt;
    return it->second;
}

double gradePoint(double score) {
    if (score >= 90) return 4.0;
    if (score >= 85) return 3.7;
    if (score >= 82) return 3.3;
    if (score >= 78) return 3.0;
    if (score >= 75) return 2.7;
    if (score >= 72) return 2.3;
    if (score >= 68) return 2.0;
    if (score >= 64) return 1.5;
    if (score >= 60) return 1.0;
    return 0.0;
}

std::string gradeLevel(double score) {
    if (score >= 90) return "优秀";
    if (score >= 80) return "良好";
    if (score >= 70) return "中等";
    if (score >= 60) return "及格";
    return "不及格";
}

double computeGpa(const ClassDataset& dataset, const std::string& studentNo) {
    double weighted = 0.0;
    double credits = 0.0;
    for (const auto& subject : dataset.subjects) {
        auto score = gradeOf(dataset, studentNo, subject.name);
        if (!score) continue;
        weighted += gradePoint(*score) * subject.credit;
        credits += subject.credit;
    }
    return credits > 0 ? weighted / credits : 0.0;
}

std::vector<ScoreDistribution> computeScoreDistribution(
    const ClassDataset& dataset) {
    std::vector<ScoreDistribution> buckets = {
        {"优秀", "90-100", 0, 0.0},
        {"良好", "80-89", 0, 0.0},
        {"中等", "70-79", 0, 0.0},
        {"及格", "60-69", 0, 0.0},
        {"不及格", "<60", 0, 0.0},
    };
    int participants = 0;
    for (const auto& student : dataset.students) {
        double total = 0.0;
        int graded = 0;
        for (const auto& subject : dataset.subjects) {
            auto score = gradeOf(dataset, student.studentNo(), subject.name);
            if (score) {
                total += *score;
                ++graded;
            }
        }
        if (graded == 0) continue;
        ++participants;
        double average = total / graded;
        if (average >= 90) {
            ++buckets[0].count;
        } else if (average >= 80) {
            ++buckets[1].count;
        } else if (average >= 70) {
            ++buckets[2].count;
        } else if (average >= 60) {
            ++buckets[3].count;
        } else {
            ++buckets[4].count;
        }
    }
    for (auto& bucket : buckets) {
        bucket.percent = participants > 0
                             ? bucket.count * 100.0 / participants
                             : 0.0;
    }
    return buckets;
}

ClassStatistics computeClassStatistics(const ClassDataset& dataset) {
    ClassStatistics stats;
    stats.className = dataset.className;
    stats.studentCount = static_cast<int>(dataset.students.size());

    for (const auto& subject : dataset.subjects) {
        SubjectStat item;
        item.subject = subject.name;
        item.credit = subject.credit;
        double sum = 0.0;
        std::vector<double> scores;
        scores.reserve(dataset.students.size());
        for (const auto& student : dataset.students) {
            auto score = gradeOf(dataset, student.studentNo(), subject.name);
            if (!score) {
                ++item.missing;
                continue;
            }
            ++item.graded;
            sum += *score;
            scores.push_back(*score);
            if (item.graded == 1) {
                item.highest = item.lowest = *score;
            } else {
                item.highest = std::max(item.highest, *score);
                item.lowest = std::min(item.lowest, *score);
            }
            if (*score >= kPassScore) {
                ++item.passCount;
            } else {
                ++item.failCount;
            }
            if (*score >= kExcellentScore) {
                ++item.excellentCount;
            }
        }
        item.average = item.graded > 0 ? sum / item.graded : 0.0;
        item.passRate =
            item.graded > 0 ? item.passCount * 100.0 / item.graded : 0.0;
        item.excellentRate =
            item.graded > 0 ? item.excellentCount * 100.0 / item.graded : 0.0;
        if (!scores.empty()) {
            std::sort(scores.begin(), scores.end());
            const size_t n = scores.size();
            item.median = (n % 2 == 1)
                              ? scores[n / 2]
                              : (scores[n / 2 - 1] + scores[n / 2]) / 2.0;
            double variance = 0.0;
            for (double score : scores) {
                const double diff = score - item.average;
                variance += diff * diff;
            }
            item.stdDev = std::sqrt(variance / static_cast<double>(n));
        }
        stats.subjects.push_back(item);
    }

    double allSum = 0.0;
    int gradedStudents = 0;
    double totalSum = 0.0;
    bool firstScore = true;
    for (const auto& student : dataset.students) {
        double studentTotal = 0.0;
        int graded = 0;
        for (const auto& subject : dataset.subjects) {
            auto score = gradeOf(dataset, student.studentNo(), subject.name);
            if (!score) continue;
            ++graded;
            ++stats.overallGraded;
            allSum += *score;
            studentTotal += *score;
            if (firstScore) {
                stats.overallHighest = *score;
                stats.overallLowest = *score;
                firstScore = false;
            } else {
                stats.overallHighest = std::max(stats.overallHighest, *score);
                stats.overallLowest = std::min(stats.overallLowest, *score);
            }
            if (*score >= kPassScore) {
                ++stats.overallPass;
            } else {
                ++stats.overallFail;
            }
            if (*score >= kExcellentScore) {
                ++stats.overallExcellent;
            }
        }
        if (graded > 0) {
            ++gradedStudents;
            totalSum += studentTotal;
        }
    }

    stats.gradedStudentCount = gradedStudents;
    stats.overallAverage =
        stats.overallGraded > 0 ? allSum / stats.overallGraded : 0.0;
    stats.overallPassRate =
        stats.overallGraded > 0
            ? stats.overallPass * 100.0 / stats.overallGraded
            : 0.0;
    stats.overallExcellentRate =
        stats.overallGraded > 0
            ? stats.overallExcellent * 100.0 / stats.overallGraded
            : 0.0;
    stats.averageOfStudentTotals =
        gradedStudents > 0 ? totalSum / gradedStudents : 0.0;
    stats.distribution = computeScoreDistribution(dataset);
    return stats;
}

std::vector<RankRow> computeClassRanking(const ClassDataset& dataset,
                                         RankSort sort,
                                         const std::string& subject,
                                         bool ascending) {
    int idx = -1;
    if (sort == RankSort::BySubject) {
        idx = subjectIndex(dataset, subject);
        if (idx < 0) {
            throw ValidationException("科目不存在：" + subject);
        }
    }

    std::vector<RankRow> rows;
    rows.reserve(dataset.students.size());
    for (const auto& student : dataset.students) {
        RankRow row;
        row.studentNo = student.studentNo();
        row.name = student.name();
        row.scores.reserve(dataset.subjects.size());
        double total = 0.0;
        for (const auto& subj : dataset.subjects) {
            auto score = gradeOf(dataset, student.studentNo(), subj.name);
            row.scores.push_back(score);
            if (score) {
                total += *score;
                ++row.gradedCount;
            }
        }
        row.total = total;
        row.average = row.gradedCount > 0 ? total / row.gradedCount : 0.0;
        row.gpa = computeGpa(dataset, student.studentNo());
        rows.push_back(std::move(row));
    }

    std::sort(rows.begin(), rows.end(),
              [&](const RankRow& a, const RankRow& b) {
                  if (sort == RankSort::BySubject) {
                      bool hasA = a.scores[idx].has_value();
                      bool hasB = b.scores[idx].has_value();
                      if (hasA != hasB) return hasA;
                      if (hasA && hasB) {
                          double va = *a.scores[idx];
                          double vb = *b.scores[idx];
                          if (!nearlyEqual(va, vb)) {
                              return ascending ? va < vb : va > vb;
                          }
                      }
                      return a.studentNo < b.studentNo;
                  }
                  double ka = (sort == RankSort::ByTotal) ? a.total : a.average;
                  double kb = (sort == RankSort::ByTotal) ? b.total : b.average;
                  if (!nearlyEqual(ka, kb)) {
                      return ascending ? ka < kb : ka > kb;
                  }
                  return a.studentNo < b.studentNo;
              });

    if (sort == RankSort::BySubject) {
        int position = 0;
        int previousRank = 0;
        double previousScore = 0.0;
        bool hasPrevious = false;
        for (auto& row : rows) {
            if (!row.scores[idx]) {
                row.rank = 0;
                continue;
            }
            ++position;
            double score = *row.scores[idx];
            if (!hasPrevious || !nearlyEqual(score, previousScore)) {
                previousRank = position;
            }
            row.rank = previousRank;
            previousScore = score;
            hasPrevious = true;
        }
    } else {
        double previousKey = 0.0;
        int previousRank = 0;
        for (size_t i = 0; i < rows.size(); ++i) {
            double key = (sort == RankSort::ByTotal) ? rows[i].total
                                                     : rows[i].average;
            if (i == 0 || !nearlyEqual(key, previousKey)) {
                previousRank = static_cast<int>(i) + 1;
            }
            rows[i].rank = previousRank;
            previousKey = key;
        }
    }
    return rows;
}

StudentSummary computeStudentSummary(const ClassDataset& dataset,
                                     const std::string& studentNo) {
    const Student* student = findStudent(dataset, studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不在该班级数据中：" + studentNo);
    }

    StudentSummary summary;
    summary.studentNo = student->studentNo();
    summary.name = student->name();
    summary.className = student->className();
    summary.classSize = static_cast<int>(dataset.students.size());

    std::vector<RankRow> totalRanking =
        computeClassRanking(dataset, RankSort::ByTotal);
    std::vector<RankRow> averageRanking =
        computeClassRanking(dataset, RankSort::ByAverage);
    for (const auto& row : totalRanking) {
        if (row.studentNo == studentNo) summary.totalRank = row.rank;
    }
    for (const auto& row : averageRanking) {
        if (row.studentNo == studentNo) summary.averageRank = row.rank;
    }

    double weightedGpa = 0.0;
    double totalCredits = 0.0;
    for (const auto& subject : dataset.subjects) {
        SubjectPosition position;
        position.subject = subject.name;
        position.credit = subject.credit;
        position.score = gradeOf(dataset, studentNo, subject.name);

        double sum = 0.0;
        int graded = 0;
        int greater = 0;
        for (const auto& other : dataset.students) {
            auto otherScore =
                gradeOf(dataset, other.studentNo(), subject.name);
            if (!otherScore) continue;
            ++graded;
            sum += *otherScore;
            if (position.score &&
                *otherScore > *position.score + 1e-9) {
                ++greater;
            }
        }
        position.gradedCount = graded;
        position.classAverage = graded > 0 ? sum / graded : 0.0;
        position.rank = position.score ? greater + 1 : 0;
        summary.subjects.push_back(position);

        if (position.score) {
            ++summary.gradedCount;
            summary.total += *position.score;
            weightedGpa += gradePoint(*position.score) * subject.credit;
            totalCredits += subject.credit;
        }
    }
    summary.average = summary.gradedCount > 0
                          ? summary.total / summary.gradedCount
                          : 0.0;
    summary.gpa = totalCredits > 0 ? weightedGpa / totalCredits : 0.0;
    return summary;
}

}
