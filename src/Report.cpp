#include "Report.h"

#include "parse.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace sgs {
namespace report {

namespace {

constexpr double kPi = 3.14159265358979323846;
const char* kColors[5] = {"#4e79a7", "#59a14f", "#f28e2b", "#e15759",
                          "#76b7b2"};

std::string fmt(double value, int precision = 1) {
    return util::formatDouble(value, precision);
}

std::string scoreText(const std::optional<double>& score, int precision = 1) {
    return score ? util::formatDouble(*score, precision) : "—";
}

std::string rankText(int rank) {
    return rank > 0 ? std::to_string(rank) : "—";
}

std::string makePath(const std::string& dir, const std::string& stem,
                     const std::string& extension) {
    std::string base = dir + "/" + stem + "_" + util::nowFileStamp();
    std::string path = base + extension;
    int suffix = 1;
    while (storage::fileExists(path)) {
        path = base + "_" + std::to_string(suffix++) + extension;
    }
    return path;
}

std::string headTeacherName(const GradeSystem& system,
                            const std::string& className) {
    const Teacher* teacher = system.teacherOfClass(className);
    if (teacher == nullptr) return "未分配";
    return teacher->name() + "（" + teacher->teacherNo() + "）";
}

std::string sortLabel(RankSort sort) {
    switch (sort) {
        case RankSort::ByTotal: return "总分";
        case RankSort::ByAverage: return "平均分";
        case RankSort::BySubject: return "单科";
    }
    return "";
}

int totalScoreCount(const ClassDataset& dataset,
                    const std::string& studentNo) {
    int count = 0;
    for (const auto& subject : dataset.subjects) {
        if (dataset.grades.count({studentNo, subject.name}) != 0) ++count;
    }
    return count;
}

double totalScore(const ClassDataset& dataset,
                  const std::string& studentNo) {
    double total = 0.0;
    for (const auto& subject : dataset.subjects) {
        auto it = dataset.grades.find({studentNo, subject.name});
        if (it != dataset.grades.end()) total += it->second;
    }
    return total;
}

std::string buildStudentReport(const GradeSystem& system,
                               const Student& student,
                               const StudentSummary& summary,
                               const std::string& onlySubject) {
    const SubjectPosition* filtered = nullptr;
    if (!onlySubject.empty()) {
        for (const auto& item : summary.subjects) {
            if (item.subject == onlySubject) {
                filtered = &item;
                break;
            }
        }
        if (filtered == nullptr) {
            throw ValidationException("科目不存在：" + onlySubject);
        }
    }

    std::ostringstream out;
    out << "==============================================================\n"
        << "                      学生个人成绩报表\n"
        << "==============================================================\n";
    out << "生成时间：" << util::nowTimestamp() << "\n";
    out << "学号：" << student.studentNo() << "    姓名：" << student.name()
        << "    性别：" << student.gender() << "\n";
    out << "年级：" << student.gradeName() << "    班级：" << student.className()
        << "    联系方式：" << (student.phone().empty() ? "未填写" : student.phone())
        << "\n";
    out << "成绩范围：" << (onlySubject.empty() ? "全部科目"
                                              : "单科 - " + onlySubject)
        << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("科目", 12) << util::padRight("学分", 8)
        << util::padRight("成绩", 10) << util::padRight("等级", 10)
        << util::padRight("绩点", 8) << util::padRight("班级平均", 12)
        << util::padRight("单科排名", 12) << "\n";
    for (const auto& item : summary.subjects) {
        if (filtered != nullptr && item.subject != onlySubject) continue;
        out << util::padRight(item.subject, 12)
            << util::padRight(fmt(item.credit, 1), 8)
            << util::padRight(scoreText(item.score), 10)
            << util::padRight(item.score ? gradeLevel(*item.score) : "—", 10)
            << util::padRight(item.score ? fmt(gradePoint(*item.score), 1)
                                         : "—",
                              8)
            << util::padRight(item.gradedCount > 0
                                  ? fmt(item.classAverage)
                                  : "—",
                              12)
            << util::padRight(
                   item.rank > 0
                       ? std::to_string(item.rank) + " / " +
                             std::to_string(item.gradedCount)
                       : "—",
                   12)
            << "\n";
    }
    out << "--------------------------------------------------------------\n";
    if (filtered != nullptr) {
        out << "筛选科目：" << filtered->subject << "\n";
        out << "该科成绩：" << scoreText(filtered->score) << "    等级："
            << (filtered->score ? gradeLevel(*filtered->score) : "—")
            << "    绩点："
            << (filtered->score ? fmt(gradePoint(*filtered->score), 1) : "—")
            << "\n";
        out << "班级平均：" << (filtered->gradedCount > 0
                                   ? fmt(filtered->classAverage)
                                   : "—")
            << "    单科排名："
            << (filtered->rank > 0
                    ? std::to_string(filtered->rank) + " / " +
                          std::to_string(filtered->gradedCount)
                    : "—")
            << "\n";
        out << "--------------------------------------------------------------\n";
        out << "全部科目汇总（仅供参考）：\n";
    }
    out << "已录入科目：" << summary.gradedCount << " / "
        << summary.subjects.size() << "\n";
    out << "总分：" << fmt(summary.total) << "\n";
    out << "平均分：" << fmt(summary.average) << "\n";
    out << "绩点 GPA：" << fmt(summary.gpa, 2) << "\n";
    out << "班级人数：" << summary.classSize << "\n";
    out << "总分排名：" << summary.totalRank << " / " << summary.classSize
        << "\n";
    out << "平均分排名：" << summary.averageRank << " / "
        << summary.classSize << "\n";
    out << "--------------------------------------------------------------\n";
    out << "说明：排名基于已录入成绩计算；并列成绩采用同名次、后续跳号规则。\n";
    out << "绩点规则：90-100→4.0，85-89→3.7，82-84→3.3，78-81→3.0，"
           "75-77→2.7，\n"
        << "          72-74→2.3，68-71→2.0，64-67→1.5，60-63→1.0，<60→0。\n";
    out << "（本报表由学生成绩管理系统自动生成）\n";
    (void)system;
    return out.str();
}

std::string buildRosterText(const GradeSystem& system,
                            const ClassDataset& dataset) {
    std::ostringstream out;
    out << "==============================================================\n"
        << "                      班级学生信息表\n"
        << "==============================================================\n";
    out << "班级：" << dataset.className << "    班主任："
        << headTeacherName(system, dataset.className)
        << "    学生人数：" << dataset.students.size() << "\n";
    out << "生成时间：" << util::nowTimestamp() << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("序号", 6) << util::padRight("学号", 14)
        << util::padRight("姓名", 10) << util::padRight("性别", 8)
        << util::padRight("年级", 10) << util::padRight("班级", 16)
        << util::padRight("联系方式", 16) << util::padRight("状态", 8)
        << "\n";
    std::vector<Student> students = dataset.students;
    std::sort(students.begin(), students.end(),
              [](const Student& a, const Student& b) {
                  return a.studentNo() < b.studentNo();
              });
    int index = 1;
    for (const auto& student : students) {
        out << util::padRight(std::to_string(index++), 6)
            << util::padRight(student.studentNo(), 14)
            << util::padRight(student.name(), 10)
            << util::padRight(student.gender(), 8)
            << util::padRight(student.gradeName(), 10)
            << util::padRight(student.className(), 16)
            << util::padRight(student.phone().empty() ? "—" : student.phone(),
                              16)
            << util::padRight(student.active() ? "正常" : "禁用", 8) << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "（本表由学生成绩管理系统自动生成）\n";
    return out.str();
}

std::string buildGradesText(const GradeSystem& system,
                            const ClassDataset& dataset) {
    std::ostringstream out;
    out << "==============================================================\n"
        << "                      班级全科成绩单\n"
        << "==============================================================\n";
    out << "班级：" << dataset.className << "    班主任："
        << headTeacherName(system, dataset.className)
        << "    学生人数：" << dataset.students.size() << "\n";
    out << "生成时间：" << util::nowTimestamp() << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("序号", 6) << util::padRight("学号", 14)
        << util::padRight("姓名", 10);
    for (const auto& subject : dataset.subjects) {
        out << util::padLeft(util::truncateDisplay(subject.name, 8), 10);
    }
    out << util::padLeft("总分", 10) << util::padLeft("平均分", 10)
        << util::padLeft("GPA", 8) << "\n";

    std::vector<Student> students = dataset.students;
    std::sort(students.begin(), students.end(),
              [](const Student& a, const Student& b) {
                  return a.studentNo() < b.studentNo();
              });
    int index = 1;
    for (const auto& student : students) {
        int graded = totalScoreCount(dataset, student.studentNo());
        double total = totalScore(dataset, student.studentNo());
        double average = graded > 0 ? total / graded : 0.0;
        out << util::padRight(std::to_string(index++), 6)
            << util::padRight(student.studentNo(), 14)
            << util::padRight(student.name(), 10);
        for (const auto& subject : dataset.subjects) {
            auto it = dataset.grades.find({student.studentNo(), subject.name});
            std::string text = it == dataset.grades.end()
                                   ? "—"
                                   : fmt(it->second);
            out << util::padLeft(text, 10);
        }
        out << util::padLeft(graded > 0 ? fmt(total) : "—", 10)
            << util::padLeft(graded > 0 ? fmt(average) : "—", 10)
            << util::padLeft(graded > 0
                                 ? fmt(computeGpa(dataset, student.studentNo()),
                                       2)
                                 : "—",
                             8)
            << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "说明：未录入成绩显示为“—”；GPA 按科目学分加权计算。\n";
    return out.str();
}

std::string buildRankingText(const GradeSystem& system,
                             const ClassDataset& dataset,
                             const std::vector<RankRow>& rows,
                             RankSort sort, const std::string& subject,
                             bool ascending) {
    std::ostringstream out;
    out << "==============================================================\n"
        << "                      班级成绩排名表\n"
        << "==============================================================\n";
    out << "班级：" << dataset.className << "    班主任："
        << headTeacherName(system, dataset.className) << "\n";
    out << "排名依据：" << sortLabel(sort);
    if (sort == RankSort::BySubject) out << "（" << subject << "）";
    out << "    排序方式：" << (ascending ? "升序" : "降序") << "\n";
    out << "生成时间：" << util::nowTimestamp() << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("排名", 6) << util::padRight("学号", 14)
        << util::padRight("姓名", 10);
    for (const auto& item : dataset.subjects) {
        out << util::padLeft(util::truncateDisplay(item.name, 8), 10);
    }
    out << util::padLeft("总分", 10) << util::padLeft("平均分", 10)
        << util::padLeft("GPA", 8) << "\n";
    for (const auto& row : rows) {
        out << util::padRight(rankText(row.rank), 6)
            << util::padRight(row.studentNo, 14)
            << util::padRight(row.name, 10);
        for (size_t i = 0; i < row.scores.size(); ++i) {
            out << util::padLeft(scoreText(row.scores[i]), 10);
        }
        out << util::padLeft(fmt(row.total), 10)
            << util::padLeft(fmt(row.average), 10)
            << util::padLeft(fmt(row.gpa, 2), 8) << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "说明：并列成绩采用同名次、后续跳号规则；未录入科目显示为“—”。\n";
    return out.str();
}

std::string buildStatsText(const GradeSystem& system,
                           const ClassDataset& dataset,
                           const ClassStatistics& stats) {
    std::ostringstream out;
    out << "==============================================================\n"
        << "                      班级学业统计报表\n"
        << "==============================================================\n";
    out << "班级：" << dataset.className << "    班主任："
        << headTeacherName(system, dataset.className) << "\n";
    out << "学生人数：" << stats.studentCount
        << "    有成绩学生：" << stats.gradedStudentCount
        << "    生成时间：" << util::nowTimestamp() << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("科目", 12) << util::padLeft("学分", 8)
        << util::padLeft("已录入", 8) << util::padLeft("缺考", 8)
        << util::padLeft("平均分", 10) << util::padLeft("最高分", 10)
        << util::padLeft("最低分", 10) << util::padLeft("及格", 8)
        << util::padLeft("不及格", 10) << util::padLeft("及格率", 10) << "\n";
    for (const auto& item : stats.subjects) {
        out << util::padRight(item.subject, 12)
            << util::padLeft(fmt(item.credit, 1), 8)
            << util::padLeft(std::to_string(item.graded), 8)
            << util::padLeft(std::to_string(item.missing), 8)
            << util::padLeft(item.graded > 0 ? fmt(item.average) : "—", 10)
            << util::padLeft(item.graded > 0 ? fmt(item.highest) : "—", 10)
            << util::padLeft(item.graded > 0 ? fmt(item.lowest) : "—", 10)
            << util::padLeft(std::to_string(item.passCount), 8)
            << util::padLeft(std::to_string(item.failCount), 10)
            << util::padLeft(item.graded > 0 ? fmt(item.passRate) + "%" : "—",
                             10)
            << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "全班成绩：已录入 " << stats.overallGraded << " 条，平均分 "
        << (stats.overallGraded > 0 ? fmt(stats.overallAverage) : "—")
        << "，最高分 "
        << (stats.overallGraded > 0 ? fmt(stats.overallHighest) : "—")
        << "，最低分 "
        << (stats.overallGraded > 0 ? fmt(stats.overallLowest) : "—") << "\n";
    out << "及格 " << stats.overallPass << " 条，不及格 " << stats.overallFail
        << " 条，整体及格率 "
        << (stats.overallGraded > 0 ? fmt(stats.overallPassRate) + "%" : "—")
        << "\n";
    out << "班级人均总分：" << fmt(stats.averageOfStudentTotals) << "\n";
    out << "优秀（≥90 分）" << stats.overallExcellent << " 条，整体优秀率 "
        << (stats.overallGraded > 0 ? fmt(stats.overallExcellentRate) + "%"
                                    : "—")
        << "\n";
    out << "--------------------------------------------------------------\n";
    out << "各科离散程度与优秀率：\n";
    out << util::padRight("科目", 12) << util::padLeft("中位数", 10)
        << util::padLeft("标准差", 10) << util::padLeft("优秀人数", 10)
        << util::padLeft("优秀率", 10) << "\n";
    for (const auto& item : stats.subjects) {
        out << util::padRight(item.subject, 12)
            << util::padLeft(item.graded > 0 ? fmt(item.median) : "—", 10)
            << util::padLeft(item.graded > 0 ? fmt(item.stdDev, 2) : "—", 10)
            << util::padLeft(std::to_string(item.excellentCount), 10)
            << util::padLeft(
                   item.graded > 0 ? fmt(item.excellentRate) + "%" : "—", 10)
            << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "成绩分布（按学生平均分）：\n";
    for (const auto& bucket : stats.distribution) {
        out << "  " << util::padRight(bucket.label, 8)
            << util::padRight("(" + bucket.range + ")", 12)
            << util::padRight(std::to_string(bucket.count) + " 人", 10)
            << fmt(bucket.percent) << "%\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "（本报表由学生成绩管理系统自动生成）\n";
    return out.str();
}

std::string htmlEscape(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string pieSvg(const std::vector<ScoreDistribution>& distribution) {
    const int cx = 160;
    const int cy = 160;
    const double radius = 118.0;
    int total = 0;
    for (const auto& bucket : distribution) total += bucket.count;

    std::ostringstream svg;
    svg << "<svg viewBox=\"0 0 320 320\" role=\"img\" "
           "aria-label=\"成绩分布饼图\">";
    if (total == 0) {
        svg << "<circle cx=\"160\" cy=\"160\" r=\"118\" fill=\"#e5e7eb\"/>"
            << "<text x=\"160\" y=\"165\" text-anchor=\"middle\" "
               "fill=\"#6b7280\" font-size=\"14\">暂无成绩数据</text>";
    } else {
        double start = -90.0;
        for (size_t i = 0; i < distribution.size(); ++i) {
            if (distribution[i].count <= 0) continue;
            double sweep = distribution[i].count * 360.0 / total;
            if (sweep >= 359.99) {
                svg << "<circle cx=\"160\" cy=\"160\" r=\"118\" fill=\""
                    << kColors[i] << "\"/>";
                break;
            }
            double end = start + sweep;
            double startRad = start * kPi / 180.0;
            double endRad = end * kPi / 180.0;
            double x1 = cx + radius * std::cos(startRad);
            double y1 = cy + radius * std::sin(startRad);
            double x2 = cx + radius * std::cos(endRad);
            double y2 = cy + radius * std::sin(endRad);
            int largeArc = sweep > 180.0 ? 1 : 0;
            svg << std::fixed << std::setprecision(2)
                << "<path d=\"M " << cx << " " << cy << " L " << x1 << " "
                << y1 << " A " << radius << " " << radius << " 0 "
                << largeArc << " 1 " << x2 << " " << y2
                << " Z\" fill=\"" << kColors[i]
                << "\" stroke=\"#ffffff\" stroke-width=\"2\"/>";
            start = end;
        }
    }
    svg << "</svg>";
    return svg.str();
}

std::string barSvg(const std::vector<ScoreDistribution>& distribution) {
    const double left = 52.0;
    const double top = 24.0;
    const double plotWidth = 470.0;
    const double plotHeight = 230.0;
    const double baseY = top + plotHeight;
    int maxCount = 1;
    for (const auto& bucket : distribution) {
        maxCount = std::max(maxCount, bucket.count);
    }

    std::ostringstream svg;
    svg << "<svg viewBox=\"0 0 560 330\" role=\"img\" "
           "aria-label=\"分数段柱状图\">";
    int gridSteps = std::min(4, std::max(1, maxCount));
    for (int i = 0; i <= gridSteps; ++i) {
        double fraction = static_cast<double>(i) / gridSteps;
        double y = baseY - plotHeight * fraction;
        int value = static_cast<int>(std::round(maxCount * fraction));
        svg << "<line x1=\"" << left << "\" y1=\"" << y << "\" x2=\""
            << left + plotWidth << "\" y2=\"" << y
            << "\" stroke=\"#e5e7eb\" stroke-width=\"1\"/>";
        svg << "<text x=\"" << left - 10 << "\" y=\"" << y + 4
            << "\" text-anchor=\"end\" font-size=\"11\" fill=\"#9ca3af\">"
            << value << "</text>";
    }
    double step = plotWidth / 5.0;
    double barWidth = step * 0.56;
    for (size_t i = 0; i < distribution.size() && i < 5; ++i) {
        const auto& bucket = distribution[i];
        double x = left + step * i + (step - barWidth) / 2.0;
        double height = plotHeight * bucket.count / maxCount;
        double y = baseY - height;
        svg << std::fixed << std::setprecision(2);
        svg << "<rect x=\"" << x << "\" y=\"" << y << "\" width=\""
            << barWidth << "\" height=\"" << std::max(height, 0.0)
            << "\" rx=\"5\" fill=\"" << kColors[i] << "\"/>";
        svg << "<text x=\"" << x + barWidth / 2.0 << "\" y=\""
            << (bucket.count > 0 ? y - 8 : y - 4)
            << "\" text-anchor=\"middle\" font-size=\"12\" "
               "fill=\"#4b5563\">"
            << bucket.count << "人</text>";
        svg << "<text x=\"" << x + barWidth / 2.0 << "\" y=\""
            << baseY + 22
            << "\" text-anchor=\"middle\" font-size=\"13\" "
               "fill=\"#374151\">"
            << htmlEscape(bucket.label) << "</text>";
        svg << "<text x=\"" << x + barWidth / 2.0 << "\" y=\""
            << baseY + 40
            << "\" text-anchor=\"middle\" font-size=\"11\" "
               "fill=\"#9ca3af\">"
            << htmlEscape(bucket.range) << "</text>";
    }
    svg << "<line x1=\"" << left << "\" y1=\"" << baseY << "\" x2=\""
        << left + plotWidth << "\" y2=\"" << baseY
        << "\" stroke=\"#9ca3af\" stroke-width=\"1\"/>";
    svg << "</svg>";
    return svg.str();
}

std::string buildHtml(const GradeSystem& system,
                      const ClassDataset& dataset,
                      const ClassStatistics& stats,
                      const std::vector<RankRow>& ranking) {
    std::ostringstream out;
    out << "<!DOCTYPE html>\n<html lang=\"zh-CN\">\n<head>\n"
        << "<meta charset=\"utf-8\">\n"
        << "<meta name=\"viewport\" content=\"width=device-width, "
           "initial-scale=1\">\n"
        << "<title>班级成绩分析报告 - " << htmlEscape(dataset.className)
        << "</title>\n"
        << "<style>\n"
        << ":root{--bg:#f6f8fb;--card:#fff;--text:#1f2937;--muted:#6b7280;"
           "--line:#e5e7eb;--accent:#2563eb;}\n"
        << "*{box-sizing:border-box;}\n"
        << "body{margin:0;background:var(--bg);color:var(--text);"
           "font-family:\"Microsoft YaHei\",\"PingFang SC\",\"Segoe UI\","
           "sans-serif;}\n"
        << ".container{max-width:1100px;margin:0 auto;padding:32px 20px 48px;}\n"
        << "h1{font-size:26px;margin:0 0 8px;}\n"
        << "h2{font-size:17px;margin:0 0 12px;}\n"
        << ".meta{color:var(--muted);font-size:14px;line-height:1.8;}\n"
        << ".cards{display:grid;grid-template-columns:repeat(auto-fit,"
           "minmax(150px,1fr));gap:16px;margin:24px 0;}\n"
        << ".card{background:var(--card);border:1px solid var(--line);"
           "border-radius:12px;padding:16px 18px;}\n"
        << ".card .label{color:var(--muted);font-size:13px;}\n"
        << ".card .value{font-size:25px;font-weight:700;margin-top:6px;"
           "color:var(--accent);}\n"
        << ".charts{display:grid;grid-template-columns:repeat(auto-fit,"
           "minmax(340px,1fr));gap:16px;margin-bottom:24px;}\n"
        << ".chart{background:var(--card);border:1px solid var(--line);"
           "border-radius:12px;padding:18px;}\n"
        << ".chart svg{width:100%;height:auto;display:block;}\n"
        << ".legend{margin-top:10px;display:grid;gap:6px;font-size:14px;}\n"
        << ".legend-item{display:flex;align-items:center;gap:8px;"
           "color:#374151;}\n"
        << ".dot{width:10px;height:10px;border-radius:50%;"
           "display:inline-block;flex:none;}\n"
        << ".table-wrap{overflow-x:auto;border:1px solid var(--line);"
           "border-radius:12px;margin-bottom:24px;background:var(--card);}\n"
        << "table{width:100%;border-collapse:collapse;font-size:14px;}\n"
        << "th,td{padding:10px 12px;border-bottom:1px solid var(--line);"
           "text-align:center;white-space:nowrap;}\n"
        << "th{background:#eef2f7;color:#374151;font-weight:600;}\n"
        << "tbody tr:hover{background:#f9fafb;}\n"
        << "tbody tr:last-child td{border-bottom:none;}\n"
        << ".note{color:var(--muted);font-size:13px;line-height:1.8;"
           "margin-top:8px;}\n"
        << "@media print{body{background:#fff;}.container{max-width:none;}}\n"
        << "</style>\n</head>\n<body>\n<div class=\"container\">\n";

    out << "<h1>班级成绩分析报告</h1>\n"
        << "<div class=\"meta\">班级：" << htmlEscape(dataset.className)
        << " ｜ 班主任：" << htmlEscape(headTeacherName(system, dataset.className))
        << " ｜ 学生人数：" << stats.studentCount
        << " ｜ 生成时间：" << util::nowTimestamp() << "</div>\n";

    out << "<div class=\"cards\">\n";
    auto card = [&](const std::string& label, const std::string& value) {
        out << "<div class=\"card\"><div class=\"label\">"
            << htmlEscape(label) << "</div><div class=\"value\">"
            << htmlEscape(value) << "</div></div>\n";
    };
    card("全班平均分",
         stats.overallGraded > 0 ? fmt(stats.overallAverage) : "—");
    card("最高分",
         stats.overallGraded > 0 ? fmt(stats.overallHighest) : "—");
    card("最低分",
         stats.overallGraded > 0 ? fmt(stats.overallLowest) : "—");
    card("整体及格率",
         stats.overallGraded > 0 ? fmt(stats.overallPassRate) + "%" : "—");
    card("整体优秀率",
         stats.overallGraded > 0 ? fmt(stats.overallExcellentRate) + "%" : "—");
    card("人均总分", fmt(stats.averageOfStudentTotals));
    out << "</div>\n";

    out << "<div class=\"charts\">\n<div class=\"chart\">\n"
        << "<h2>成绩分布（饼图）</h2>\n"
        << pieSvg(stats.distribution)
        << "<div class=\"legend\">\n";
    for (size_t i = 0; i < stats.distribution.size(); ++i) {
        const auto& bucket = stats.distribution[i];
        out << "<div class=\"legend-item\"><span class=\"dot\" "
               "style=\"background:"
            << kColors[i] << "\"></span>"
            << htmlEscape(bucket.label) << "（"
            << htmlEscape(bucket.range) << "）：" << bucket.count << " 人（"
            << fmt(bucket.percent) << "%）</div>\n";
    }
    out << "</div>\n</div>\n<div class=\"chart\">\n"
        << "<h2>分数段人数（柱状图）</h2>\n"
        << barSvg(stats.distribution)
        << "<div class=\"note\">按学生平均分划分分数段，仅统计已有成绩的学生。</div>\n"
        << "</div>\n</div>\n";

    out << "<h2>科目统计</h2>\n<div class=\"table-wrap\"><table>\n"
        << "<thead><tr><th>科目</th><th>学分</th><th>已录入</th>"
           "<th>缺考</th><th>平均分</th><th>最高分</th><th>最低分</th>"
           "<th>中位数</th><th>标准差</th>"
           "<th>及格人数</th><th>不及格人数</th><th>及格率</th>"
           "<th>优秀率</th></tr></thead>\n"
        << "<tbody>\n";
    for (const auto& item : stats.subjects) {
        out << "<tr><td>" << htmlEscape(item.subject) << "</td><td>"
            << fmt(item.credit, 1) << "</td><td>" << item.graded
            << "</td><td>" << item.missing << "</td><td>"
            << (item.graded > 0 ? fmt(item.average) : "—")
            << "</td><td>" << (item.graded > 0 ? fmt(item.highest) : "—")
            << "</td><td>" << (item.graded > 0 ? fmt(item.lowest) : "—")
            << "</td><td>" << (item.graded > 0 ? fmt(item.median) : "—")
            << "</td><td>" << (item.graded > 0 ? fmt(item.stdDev, 2) : "—")
            << "</td><td>" << item.passCount << "</td><td>"
            << item.failCount << "</td><td>"
            << (item.graded > 0 ? fmt(item.passRate) + "%" : "—")
            << "</td><td>"
            << (item.graded > 0 ? fmt(item.excellentRate) + "%" : "—")
            << "</td></tr>\n";
    }
    out << "</tbody>\n</table></div>\n";

    out << "<h2>班级排名（按总分）</h2>\n<div class=\"table-wrap\"><table>\n"
        << "<thead><tr><th>排名</th><th>学号</th><th>姓名</th>";
    for (const auto& subject : dataset.subjects) {
        out << "<th>" << htmlEscape(subject.name) << "</th>";
    }
    out << "<th>总分</th><th>平均分</th><th>GPA</th></tr></thead>\n<tbody>\n";
    for (const auto& row : ranking) {
        out << "<tr><td>" << rankText(row.rank) << "</td><td>"
            << htmlEscape(row.studentNo) << "</td><td>"
            << htmlEscape(row.name) << "</td>";
        for (const auto& score : row.scores) {
            out << "<td>" << scoreText(score) << "</td>";
        }
        out << "<td>" << fmt(row.total) << "</td><td>" << fmt(row.average)
            << "</td><td>" << fmt(row.gpa, 2) << "</td></tr>\n";
    }
    out << "</tbody>\n</table></div>\n";
    out << "<div class=\"note\">说明：并列成绩采用同名次、后续跳号规则；"
           "未录入成绩显示为“—”；GPA 按学分加权计算。</div>\n";
    out << "<div class=\"note\">（本报告由学生成绩管理系统自动生成，"
           "统计数据已同时保存为 TXT 文件。）</div>\n";
    out << "</div>\n</body>\n</html>\n";
    return out.str();
}

}

void printDistribution(const std::vector<ScoreDistribution>& distribution,
                       const std::string& title) {
    std::cout << "\n" << title << "\n";
    for (const auto& bucket : distribution) {
        int barLength = 0;
        if (bucket.count > 0) {
            barLength = static_cast<int>(
                std::round(bucket.percent / 100.0 * 30.0));
            barLength = std::max(1, barLength);
        }
        std::cout << "  "
                  << util::padRight(bucket.label + " (" + bucket.range + ")",
                                   20)
                  << util::repeatText("█", static_cast<size_t>(barLength))
                  << std::string(static_cast<size_t>(30 - barLength), ' ')
                  << "  " << util::padLeft(std::to_string(bucket.count), 3)
                  << " 人 "
                  << util::padRight(fmt(bucket.percent) + "%", 8) << "\n";
    }
}

void printClassStatistics(const GradeSystem& system,
                          const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    ClassStatistics stats = computeClassStatistics(dataset);

    util::clearScreen();
    util::showTitle("班级学业统计 - " + className);
    std::cout << "班主任：" << headTeacherName(system, className)
              << "    学生人数：" << stats.studentCount
              << "    有成绩学生：" << stats.gradedStudentCount << "\n";
    util::showLine('-', 88);
    std::cout << util::padRight("科目", 12) << util::padLeft("学分", 8)
              << util::padLeft("已录入", 8) << util::padLeft("缺考", 8)
              << util::padLeft("平均分", 10) << util::padLeft("最高分", 10)
              << util::padLeft("最低分", 10) << util::padLeft("及格", 8)
              << util::padLeft("不及格", 10) << util::padLeft("及格率", 10)
              << "\n";
    for (const auto& item : stats.subjects) {
        std::cout << util::padRight(item.subject, 12)
                  << util::padLeft(fmt(item.credit, 1), 8)
                  << util::padLeft(std::to_string(item.graded), 8)
                  << util::padLeft(std::to_string(item.missing), 8)
                  << util::padLeft(item.graded > 0 ? fmt(item.average) : "—",
                                   10)
                  << util::padLeft(item.graded > 0 ? fmt(item.highest) : "—",
                                   10)
                  << util::padLeft(item.graded > 0 ? fmt(item.lowest) : "—",
                                   10)
                  << util::padLeft(std::to_string(item.passCount), 8)
                  << util::padLeft(std::to_string(item.failCount), 10)
                  << util::padLeft(
                         item.graded > 0 ? fmt(item.passRate) + "%" : "—", 10)
                  << "\n";
    }
    util::showLine('-', 88);
    std::cout << "全班成绩：已录入 " << stats.overallGraded << " 条，平均分 "
              << (stats.overallGraded > 0 ? fmt(stats.overallAverage) : "—")
              << "，最高分 "
              << (stats.overallGraded > 0 ? fmt(stats.overallHighest) : "—")
              << "，最低分 "
              << (stats.overallGraded > 0 ? fmt(stats.overallLowest) : "—")
              << "\n"
              << "及格 " << stats.overallPass << " 条，不及格 "
              << stats.overallFail << " 条，整体及格率 "
              << (stats.overallGraded > 0
                      ? fmt(stats.overallPassRate) + "%"
                      : "—")
              << "；班级人均总分：" << fmt(stats.averageOfStudentTotals)
              << "\n";
    util::showLine('-', 88);
    std::cout << "各科离散程度与优秀率：\n"
              << util::padRight("科目", 12) << util::padLeft("中位数", 10)
              << util::padLeft("标准差", 10) << util::padLeft("优秀人数", 10)
              << util::padLeft("优秀率", 10) << "\n";
    for (const auto& item : stats.subjects) {
        std::cout << util::padRight(item.subject, 12)
                  << util::padLeft(item.graded > 0 ? fmt(item.median) : "—",
                                   10)
                  << util::padLeft(item.graded > 0 ? fmt(item.stdDev, 2) : "—",
                                   10)
                  << util::padLeft(std::to_string(item.excellentCount), 10)
                  << util::padLeft(
                         item.graded > 0 ? fmt(item.excellentRate) + "%" : "—",
                         10)
                  << "\n";
    }
    std::cout << "全班优秀（≥90 分）" << stats.overallExcellent << " 条，优秀率 "
              << (stats.overallGraded > 0
                      ? fmt(stats.overallExcellentRate) + "%"
                      : "—")
              << "；标准差越大表示成绩越参差。\n";
    printDistribution(stats.distribution, "成绩分布（按学生平均分）：");
}

void printClassRanking(const GradeSystem& system,
                       const std::string& className, RankSort sort,
                       const std::string& subject, bool ascending) {
    ClassDataset dataset = system.datasetOfClass(className);
    std::vector<RankRow> rows =
        computeClassRanking(dataset, sort, subject, ascending);

    util::clearScreen();
    std::string title = "班级排名 - " + className + "（" + sortLabel(sort);
    if (sort == RankSort::BySubject) title += "：" + subject;
    title += ascending ? "，升序）" : "，降序）";
    util::showTitle(title);
    std::cout << util::padRight("排名", 6) << util::padRight("学号", 14)
              << util::padRight("姓名", 10);
    for (const auto& item : dataset.subjects) {
        std::cout << util::padLeft(util::truncateDisplay(item.name, 8), 10);
    }
    std::cout << util::padLeft("总分", 10) << util::padLeft("平均分", 10)
              << util::padLeft("GPA", 8) << "\n";
    util::showLine('-', 88);
    for (const auto& row : rows) {
        std::cout << util::padRight(rankText(row.rank), 6)
                  << util::padRight(row.studentNo, 14)
                  << util::padRight(row.name, 10);
        for (const auto& score : row.scores) {
            std::cout << util::padLeft(scoreText(score), 10);
        }
        std::cout << util::padLeft(fmt(row.total), 10)
                  << util::padLeft(fmt(row.average), 10)
                  << util::padLeft(fmt(row.gpa, 2), 8) << "\n";
    }
    util::showLine('-', 88);
    std::cout << "说明：并列成绩同名次、后续跳号；未录入成绩显示为“—”。\n";
}

std::string exportStudentReport(const GradeSystem& system,
                                const std::string& studentNo,
                                const std::string& onlySubject) {
    const Student* student = system.findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    StudentSummary summary = system.summarizeStudent(studentNo);
    std::string text =
        buildStudentReport(system, *student, summary, onlySubject);
    std::string stem =
        "student_report_" + system.sanitizeForFile(studentNo);
    if (!onlySubject.empty()) {
        stem += "_" + system.sanitizeForFile(onlySubject);
    }
    std::string path = makePath(system.exportDir(), stem, ".txt");
    storage::writeTextFile(path, text, true);
    return path;
}

std::string exportClassRoster(const GradeSystem& system,
                              const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    std::string text = buildRosterText(system, dataset);
    std::string path = makePath(
        system.exportDir(),
        "class_roster_" + system.sanitizeForFile(className), ".txt");
    storage::writeTextFile(path, text, true);
    return path;
}

std::string exportClassGrades(const GradeSystem& system,
                              const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    std::string text = buildGradesText(system, dataset);
    std::string path = makePath(
        system.exportDir(),
        "class_grades_" + system.sanitizeForFile(className), ".txt");
    storage::writeTextFile(path, text, true);
    return path;
}

std::string exportClassGradesCsv(const GradeSystem& system,
                                 const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    std::vector<std::string> header = {"学号", "姓名"};
    for (const auto& subject : dataset.subjects) {
        header.push_back(subject.name);
    }
    std::ostringstream out;
    out << parse::joinRow(header, ',') << "\n";
    for (const auto& student : dataset.students) {
        std::vector<std::string> row = {student.studentNo(), student.name()};
        for (const auto& subject : dataset.subjects) {
            auto it = dataset.grades.find({student.studentNo(), subject.name});
            if (it == dataset.grades.end()) {
                row.push_back("");  // 空单元格：导入时表示不录入该科成绩
            } else {
                row.push_back(util::formatDouble(it->second, 1));
            }
        }
        out << parse::joinRow(row, ',') << "\n";
    }
    std::string path = makePath(
        system.exportDir(),
        "class_grades_" + system.sanitizeForFile(className), ".csv");
    // 带 UTF-8 BOM：Excel 直接打开中文不乱码；readLines 读取时会自动去除
    storage::writeTextFile(path, out.str(), true);
    return path;
}

std::string exportClassRanking(const GradeSystem& system,
                               const std::string& className, RankSort sort,
                               const std::string& subject, bool ascending) {
    ClassDataset dataset = system.datasetOfClass(className);
    std::vector<RankRow> rows =
        computeClassRanking(dataset, sort, subject, ascending);
    std::string text =
        buildRankingText(system, dataset, rows, sort, subject, ascending);
    std::string stem =
        "class_ranking_" + system.sanitizeForFile(className);
    if (sort == RankSort::BySubject) {
        stem += "_" + system.sanitizeForFile(subject);
    }
    if (ascending) stem += "_asc";
    std::string path = makePath(system.exportDir(), stem, ".txt");
    storage::writeTextFile(path, text, true);
    return path;
}

std::string exportClassStatistics(const GradeSystem& system,
                                  const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    ClassStatistics stats = computeClassStatistics(dataset);
    std::string text = buildStatsText(system, dataset, stats);
    std::string path = makePath(
        system.exportDir(),
        "class_statistics_" + system.sanitizeForFile(className), ".txt");
    storage::writeTextFile(path, text, true);
    return path;
}

std::string exportLogs(const GradeSystem& system,
                       const std::vector<LogEntry>& entries,
                       const std::string& tag) {
    std::ostringstream out;
    out << "==============================================================\n"
        << "                      操作日志导出\n"
        << "==============================================================\n";
    out << "导出时间：" << util::nowTimestamp()
        << "    导出账号：" << system.currentAccount()
        << "    记录条数：" << entries.size() << "\n";
    out << "--------------------------------------------------------------\n";
    out << util::padRight("时间", 22) << util::padRight("账号", 14)
        << util::padRight("身份", 12) << util::padRight("操作", 18)
        << "详情\n";
    for (const auto& entry : entries) {
        out << util::padRight(entry.time, 22)
            << util::padRight(entry.account, 14)
            << util::padRight(entry.roleText(), 12)
            << util::padRight(util::truncateDisplay(entry.action, 18), 18)
            << entry.detail << "\n";
    }
    out << "--------------------------------------------------------------\n";
    out << "（本日志由学生成绩管理系统自动导出）\n";

    std::string path = makePath(
        system.exportDir(),
        "operation_logs_" + system.sanitizeForFile(tag.empty() ? "logs" : tag),
        ".txt");
    storage::writeTextFile(path, out.str(), true);
    return path;
}

VisualResult exportClassVisualReport(const GradeSystem& system,
                                     const std::string& className) {
    ClassDataset dataset = system.datasetOfClass(className);
    ClassStatistics stats = computeClassStatistics(dataset);
    std::vector<RankRow> ranking =
        computeClassRanking(dataset, RankSort::ByTotal);

    std::string slug = system.sanitizeForFile(className);
    VisualResult result;
    result.htmlPath =
        makePath(system.reportDir(), "class_visual_" + slug, ".html");
    result.textPath =
        makePath(system.reportDir(), "class_statistics_" + slug, ".txt");

    std::string statsText = buildStatsText(system, dataset, stats);
    storage::writeTextFile(result.textPath, statsText, true);
    std::string html = buildHtml(system, dataset, stats, ranking);
    storage::writeTextFile(result.htmlPath, html, false);
    return result;
}

}
}
