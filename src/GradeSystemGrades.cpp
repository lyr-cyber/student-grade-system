#include "GradeSystem.h"

#include "parse.h"
#include "storage.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace sgs {

namespace {

bool isNameHeader(const std::string& text) {
    std::string t = util::toLower(util::trim(text));
    return t == "姓名" || t == "name" || t == "学生姓名";
}

}  // namespace

void GradeSystem::setGrade(const std::string& studentNo,
                           const std::string& subject, double score) {
    requireLoggedIn();
    if (sessionRole_ != Role::Teacher && sessionRole_ != Role::Admin) {
        throw PermissionException("学生无成绩录入/修改权限");
    }
    const Student* student = findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    if (findSubject(subject) == nullptr) {
        throw ValidationException("科目不存在：" + subject);
    }
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (student->className() != teacher.managedClass()) {
            throw PermissionException("只能录入本人所辖班级学生的成绩");
        }
    }
    if (!std::isfinite(score) || score < kMinScore || score > kMaxScore) {
        throw ValidationException("成绩必须在 0-100 之间");
    }
    score = std::round(score * 10.0) / 10.0;

    auto it = grades_.find({studentNo, subject});
    bool existed = (it != grades_.end());
    std::string oldText = existed ? util::formatDouble(it->second, 1) : "无";
    grades_[{studentNo, subject}] = score;
    saveGrades();

    logAction(existed ? "修改成绩" : "录入成绩",
              "学生 " + studentNo + "（" + student->name() + "）科目 " +
                  subject + "，" + oldText + " -> " +
                  util::formatDouble(score, 1));
}

void GradeSystem::deleteGrade(const std::string& studentNo,
                              const std::string& subject) {
    requireAdmin();
    const Student* student = findStudent(studentNo);
    if (student == nullptr) {
        throw ValidationException("学生不存在：" + studentNo);
    }
    auto it = grades_.find({studentNo, subject});
    if (it == grades_.end()) {
        throw ValidationException("该成绩不存在：" + studentNo + " / " +
                                  subject);
    }
    double oldScore = it->second;
    grades_.erase(it);
    saveGrades();
    logAction("删除成绩",
              "学生 " + studentNo + "（" + student->name() + "）科目 " +
                  subject + "，原成绩 " + util::formatDouble(oldScore, 1));
}

ImportResult GradeSystem::importGrades(const std::string& filePath,
                                       bool applyValidOnly) {
    requireLoggedIn();
    if (sessionRole_ != Role::Teacher && sessionRole_ != Role::Admin) {
        throw PermissionException("仅教师或超级管理员可批量导入成绩");
    }
    if (sessionRole_ == Role::Teacher) {
        const Teacher& teacher = requireTeacher();
        if (teacher.managedClass().empty()) {
            throw ValidationException("尚未分配管理班级，无法导入成绩");
        }
    }
    if (!storage::fileExists(filePath)) {
        throw AppException("导入文件不存在：" + filePath);
    }

    ImportResult result;
    result.file = filePath;

    std::vector<std::pair<int, std::string>> rows;
    std::vector<std::string> raw = storage::readLines(filePath);
    for (size_t i = 0; i < raw.size(); ++i) {
        std::string line = util::trim(raw[i]);
        if (line.empty() || line[0] == '#') continue;
        rows.emplace_back(static_cast<int>(i) + 1, line);
    }
    if (rows.empty()) {
        throw AppException("导入文件中没有有效数据行");
    }

    std::vector<std::string> header = parse::splitRow(rows[0].second);
    std::string firstCell = header.empty()
                                ? std::string()
                                : util::toLower(util::trim(header[0]));
    std::string secondCell =
        header.size() >= 2 ? util::toLower(util::trim(header[1]))
                           : std::string();
    bool detailHeader = false;
    if (header.size() == 3 &&
        (firstCell == "学号" || firstCell == "studentno" ||
         firstCell == "student_no" || firstCell == "studentid")) {
        std::string third =
            util::toLower(util::trim(header[2]));
        bool subjectHeader = secondCell == "科目" ||
                             secondCell == "subject" ||
                             secondCell == "课程";
        bool scoreHeader = third == "成绩" || third == "score" ||
                           third == "分数";
        detailHeader = subjectHeader && scoreHeader;
    }
    bool matrix = !detailHeader &&
                  (firstCell == "学号" || firstCell == "studentno" ||
                   firstCell == "student_no" || firstCell == "studentid" ||
                   header.size() > 3);

    std::vector<int> subjectCols;
    size_t dataStart = 0;
    if (matrix) {
        if (header.size() < 2) {
            throw ValidationException(
                "矩阵格式表头至少需要“学号”和一列科目");
        }
        bool hasNameCol = isNameHeader(header[1]);
        size_t startCol = hasNameCol ? 2 : 1;
        for (size_t col = startCol; col < header.size(); ++col) {
            std::string subjectName = util::trim(header[col]);
            if (subjectName.empty()) continue;
            if (findSubject(subjectName) == nullptr) {
                throw ValidationException("表头中的科目不存在：" +
                                          subjectName);
            }
            subjectCols.push_back(static_cast<int>(col));
        }
        if (subjectCols.empty()) {
            throw ValidationException("表头中未找到有效科目列");
        }
        dataStart = 1;
    } else {
        bool headerLike =
            detailHeader || firstCell == "学号" || firstCell == "studentno" ||
            firstCell == "student_no" || firstCell == "studentid" ||
            secondCell == "科目" || secondCell == "subject" ||
            secondCell == "课程";
        if (headerLike) dataStart = 1;
    }

    struct Pending {
        GradeKey key;
        double score;
    };
    std::vector<Pending> pending;
    std::set<GradeKey> acceptedKeys;
    std::set<int> errorLines;
    int validRows = 0;

    for (size_t r = dataStart; r < rows.size(); ++r) {
        int lineNo = rows[r].first;
        std::vector<std::string> fields = parse::splitRow(rows[r].second);
        ++result.totalRows;
        bool rowError = false;
        std::vector<Pending> rowPending;
        std::set<GradeKey> rowKeys;

        auto report = [&](const std::string& message) {
            result.errors.push_back("第 " + std::to_string(lineNo) +
                                    " 行：" + message);
            errorLines.insert(lineNo);
            rowError = true;
        };

        std::string studentNo =
            fields.empty() ? std::string() : util::trim(fields[0]);
        if (studentNo.empty()) {
            report("学号为空");
            continue;
        }
        const Student* student = findStudent(studentNo);
        if (student == nullptr) {
            report("学号不存在：" + studentNo);
            continue;
        }
        if (sessionRole_ == Role::Teacher) {
            const Teacher& teacher = requireTeacher();
            if (student->className() != teacher.managedClass()) {
                report("不是本班学生：" + studentNo);
                continue;
            }
        }

        auto addScore = [&](const std::string& subjectName,
                            const std::string& valueText) {
            std::string text = util::trim(valueText);
            if (text.empty()) return false;
            double score = 0.0;
            if (!util::tryParseDouble(text, score) || !std::isfinite(score) ||
                score < kMinScore || score > kMaxScore) {
                report("科目“" + subjectName + "”成绩非法：" + text +
                       "（应为 0-100）");
                return true;
            }
            score = std::round(score * 10.0) / 10.0;
            GradeKey key{studentNo, subjectName};
            if (rowKeys.count(key) || acceptedKeys.count(key)) {
                report("重复的成绩记录：" + studentNo + " / " + subjectName);
                return true;
            }
            rowKeys.insert(key);
            rowPending.push_back({key, score});
            return true;
        };

        bool anyScoreCell = false;
        if (matrix) {
            for (int col : subjectCols) {
                if (col >= static_cast<int>(fields.size())) continue;
                std::string subjectName = util::trim(header[col]);
                std::string text = util::trim(fields[col]);
                if (text.empty()) continue;
                anyScoreCell = true;
                addScore(subjectName, text);
            }
            if (!anyScoreCell && !rowError) {
                report("未填写任何成绩");
            }
        } else {
            if (fields.size() < 3) {
                report("明细格式应为：学号|科目|成绩");
                continue;
            }
            std::string subjectName = util::trim(fields[1]);
            if (subjectName.empty()) {
                report("科目为空");
                continue;
            }
            if (findSubject(subjectName) == nullptr) {
                report("科目不存在：" + subjectName);
                continue;
            }
            anyScoreCell = true;
            addScore(subjectName, fields[2]);
            if (!rowError && rowPending.empty()) {
                report("成绩为空");
            }
        }

        if (rowError) {
            continue;
        }
        for (const auto& item : rowPending) {
            pending.push_back(item);
            acceptedKeys.insert(item.key);
        }
        ++validRows;
    }

    if (result.totalRows == 0) {
        throw AppException("导入文件中没有成绩数据行");
    }
    result.validRows = validRows;

    if (!result.errors.empty() && !applyValidOnly) {
        result.applied = false;
        result.appliedRows = 0;
        result.skippedRows = 0;
        return result;
    }
    if (!result.errors.empty()) {
        result.skippedRows = static_cast<int>(errorLines.size());
    }

    for (const auto& item : pending) {
        grades_[item.key] = item.score;
    }
    result.applied = true;
    result.appliedRows = static_cast<int>(pending.size());
    saveGrades();

    std::string detail = "文件 " + filePath + "，写入 " +
                         std::to_string(result.appliedRows) + " 条成绩";
    if (!result.errors.empty()) {
        detail += "，跳过 " + std::to_string(result.skippedRows) + " 行";
    }
    logAction("批量导入成绩", detail);
    return result;
}

void GradeSystem::addSubject(const std::string& nameIn, double credit) {
    requireAdmin();
    std::string name = util::trim(nameIn);
    if (name.empty() || name.size() > 40 || util::containsPipe(name)) {
        throw ValidationException("科目名称不能为空、不能包含 '|'");
    }
    if (findSubject(name) != nullptr) {
        throw ValidationException("科目已存在：" + name);
    }
    if (!std::isfinite(credit) || credit < 0.5 || credit > 10.0) {
        throw ValidationException("学分必须在 0.5-10 之间");
    }
    subjects_.emplace_back(name, credit);
    saveSubjects();
    logAction("新增科目", "科目 " + name + "，学分 " +
                              util::formatDouble(credit, 1));
}

void GradeSystem::removeSubject(const std::string& name) {
    requireAdmin();
    for (auto it = subjects_.begin(); it != subjects_.end(); ++it) {
        if (it->name != name) continue;
        int removed = 0;
        for (auto git = grades_.begin(); git != grades_.end();) {
            if (git->first.second == name) {
                git = grades_.erase(git);
                ++removed;
            } else {
                ++git;
            }
        }
        subjects_.erase(it);
        saveSubjects();
        saveGrades();
        logAction("删除科目",
                  "科目 " + name + "，连带删除 " +
                      std::to_string(removed) + " 条成绩");
        return;
    }
    throw ValidationException("科目不存在：" + name);
}

}
