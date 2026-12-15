#include "statistics.h"
#include "test_framework.h"

using namespace sgs;

namespace {

// 固定测试数据：
//   科目：数学(4 学分)、英语(3 学分)、物理(2 学分)
//   张三  S2301001: 数学 90 / 英语 85 / 物理 80  总分 255 平均 85
//   李四  S2301002: 数学 80 / 英语 80 / 物理 80  总分 240 平均 80
//   王五  S2301003: 数学 80 / 英语 80 / 物理 80  总分 240 平均 80（与李四并列）
//   赵六  S2301004: 数学 90 / 英语 90 / 物理 90  总分 270 平均 90
//   孙七  S2301005: 数学 70 / 英语 60 / 物理缺考  总分 130 平均 65
ClassDataset makeDataset() {
    ClassDataset ds;
    ds.className = "计科1班";
    ds.subjects = {Subject("数学", 4.0), Subject("英语", 3.0),
                   Subject("物理", 2.0)};
    ds.students = {
        Student("S2301001", "h", "张三", "男", "2023", "计科1班", ""),
        Student("S2301002", "h", "李四", "女", "2023", "计科1班", ""),
        Student("S2301003", "h", "王五", "男", "2023", "计科1班", ""),
        Student("S2301004", "h", "赵六", "女", "2023", "计科1班", ""),
        Student("S2301005", "h", "孙七", "男", "2023", "计科1班", ""),
    };
    ds.grades = {
        {{"S2301001", "数学"}, 90}, {{"S2301001", "英语"}, 85},
        {{"S2301001", "物理"}, 80}, {{"S2301002", "数学"}, 80},
        {{"S2301002", "英语"}, 80}, {{"S2301002", "物理"}, 80},
        {{"S2301003", "数学"}, 80}, {{"S2301003", "英语"}, 80},
        {{"S2301003", "物理"}, 80}, {{"S2301004", "数学"}, 90},
        {{"S2301004", "英语"}, 90}, {{"S2301004", "物理"}, 90},
        {{"S2301005", "数学"}, 70}, {{"S2301005", "英语"}, 60},
    };
    return ds;
}

}  // namespace

SGS_TEST(gradepoint_boundaries) {
    SGS_CHECK_NEAR(gradePoint(100.0), 4.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(90.0), 4.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(89.99), 3.7, 1e-9);
    SGS_CHECK_NEAR(gradePoint(85.0), 3.7, 1e-9);
    SGS_CHECK_NEAR(gradePoint(84.99), 3.3, 1e-9);
    SGS_CHECK_NEAR(gradePoint(82.0), 3.3, 1e-9);
    SGS_CHECK_NEAR(gradePoint(81.99), 3.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(78.0), 3.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(77.99), 2.7, 1e-9);
    SGS_CHECK_NEAR(gradePoint(75.0), 2.7, 1e-9);
    SGS_CHECK_NEAR(gradePoint(74.99), 2.3, 1e-9);
    SGS_CHECK_NEAR(gradePoint(72.0), 2.3, 1e-9);
    SGS_CHECK_NEAR(gradePoint(71.99), 2.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(68.0), 2.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(67.99), 1.5, 1e-9);
    SGS_CHECK_NEAR(gradePoint(64.0), 1.5, 1e-9);
    SGS_CHECK_NEAR(gradePoint(63.99), 1.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(60.0), 1.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(59.99), 0.0, 1e-9);
    SGS_CHECK_NEAR(gradePoint(0.0), 0.0, 1e-9);
}

SGS_TEST(grade_level_boundaries) {
    SGS_CHECK_EQ(gradeLevel(95.0), std::string("优秀"));
    SGS_CHECK_EQ(gradeLevel(90.0), std::string("优秀"));
    SGS_CHECK_EQ(gradeLevel(89.99), std::string("良好"));
    SGS_CHECK_EQ(gradeLevel(80.0), std::string("良好"));
    SGS_CHECK_EQ(gradeLevel(79.99), std::string("中等"));
    SGS_CHECK_EQ(gradeLevel(70.0), std::string("中等"));
    SGS_CHECK_EQ(gradeLevel(69.99), std::string("及格"));
    SGS_CHECK_EQ(gradeLevel(60.0), std::string("及格"));
    SGS_CHECK_EQ(gradeLevel(59.99), std::string("不及格"));
}

SGS_TEST(gpa_is_credit_weighted) {
    ClassDataset ds = makeDataset();
    // 张三: 数学 90(4.0)*4 + 英语 85(3.7)*3 + 物理 80(3.0)*2 = 33.1 / 9
    SGS_CHECK_NEAR(computeGpa(ds, "S2301001"), 33.1 / 9.0, 1e-9);
    // 孙七: 数学 70(2.0)*4 + 英语 60(1.0)*3 = 11 / 7，物理缺考不计入
    SGS_CHECK_NEAR(computeGpa(ds, "S2301005"), 11.0 / 7.0, 1e-9);
}

SGS_TEST(gpa_is_zero_without_grades) {
    ClassDataset ds = makeDataset();
    ds.grades.clear();
    SGS_CHECK_NEAR(computeGpa(ds, "S2301001"), 0.0, 1e-9);
}

SGS_TEST(ranking_by_total_uses_competition_ranking) {
    ClassDataset ds = makeDataset();
    auto rows = computeClassRanking(ds, RankSort::ByTotal);
    SGS_CHECK_EQ(rows.size(), size_t(5));
    SGS_CHECK_EQ(rows[0].studentNo, std::string("S2301004"));
    SGS_CHECK_EQ(rows[0].rank, 1);
    SGS_CHECK_NEAR(rows[0].total, 270.0, 1e-9);
    SGS_CHECK_EQ(rows[1].studentNo, std::string("S2301001"));
    SGS_CHECK_EQ(rows[1].rank, 2);
    // 李四、王五总分并列第 3，按学号升序排列
    SGS_CHECK_EQ(rows[2].studentNo, std::string("S2301002"));
    SGS_CHECK_EQ(rows[2].rank, 3);
    SGS_CHECK_EQ(rows[3].studentNo, std::string("S2301003"));
    SGS_CHECK_EQ(rows[3].rank, 3);
    // 并列之后名次跳空为第 5（1,2,3,3,5）
    SGS_CHECK_EQ(rows[4].studentNo, std::string("S2301005"));
    SGS_CHECK_EQ(rows[4].rank, 5);
    SGS_CHECK_NEAR(rows[4].total, 130.0, 1e-9);
    SGS_CHECK_EQ(rows[4].gradedCount, 2);
}

SGS_TEST(ranking_by_average_supports_ascending_order) {
    ClassDataset ds = makeDataset();
    auto rows = computeClassRanking(ds, RankSort::ByAverage, "", true);
    // 平均分升序: 孙七 65 < 李四/王五 80 < 张三 85 < 赵六 90
    SGS_CHECK_EQ(rows[0].studentNo, std::string("S2301005"));
    SGS_CHECK_EQ(rows[0].rank, 1);
    SGS_CHECK_NEAR(rows[0].average, 65.0, 1e-9);
    SGS_CHECK_EQ(rows[1].studentNo, std::string("S2301002"));
    SGS_CHECK_EQ(rows[2].studentNo, std::string("S2301003"));
    SGS_CHECK_EQ(rows[2].rank, 2);
    SGS_CHECK_EQ(rows[3].studentNo, std::string("S2301001"));
    SGS_CHECK_EQ(rows[3].rank, 4);
    SGS_CHECK_EQ(rows[4].studentNo, std::string("S2301004"));
    SGS_CHECK_EQ(rows[4].rank, 5);
}

SGS_TEST(ranking_by_subject_handles_ties) {
    ClassDataset ds = makeDataset();
    auto math = computeClassRanking(ds, RankSort::BySubject, "数学");
    SGS_CHECK_EQ(math.size(), size_t(5));
    // 张三、赵六数学 90 并列第 1；李四、王五 80 并列第 3；孙七 70 第 5
    SGS_CHECK_EQ(math[0].studentNo, std::string("S2301001"));
    SGS_CHECK_EQ(math[0].rank, 1);
    SGS_CHECK_EQ(math[1].studentNo, std::string("S2301004"));
    SGS_CHECK_EQ(math[1].rank, 1);
    SGS_CHECK_EQ(math[2].studentNo, std::string("S2301002"));
    SGS_CHECK_EQ(math[2].rank, 3);
    SGS_CHECK_EQ(math[3].studentNo, std::string("S2301003"));
    SGS_CHECK_EQ(math[3].rank, 3);
    SGS_CHECK_EQ(math[4].studentNo, std::string("S2301005"));
    SGS_CHECK_EQ(math[4].rank, 5);
}

SGS_TEST(ranking_by_subject_puts_missing_scores_last) {
    ClassDataset ds = makeDataset();
    auto physics = computeClassRanking(ds, RankSort::BySubject, "物理");
    SGS_CHECK_EQ(physics.size(), size_t(5));
    SGS_CHECK_EQ(physics[0].studentNo, std::string("S2301004"));
    SGS_CHECK_EQ(physics[0].rank, 1);
    SGS_CHECK_EQ(physics[1].rank, 2);
    SGS_CHECK_EQ(physics[2].rank, 2);
    SGS_CHECK_EQ(physics[3].rank, 2);
    // 孙七物理缺考：排在最后且名次为 0
    SGS_CHECK_EQ(physics[4].studentNo, std::string("S2301005"));
    SGS_CHECK_EQ(physics[4].rank, 0);
}

SGS_TEST(ranking_by_unknown_subject_throws) {
    ClassDataset ds = makeDataset();
    SGS_CHECK_THROWS(computeClassRanking(ds, RankSort::BySubject, "化学"),
                     ValidationException);
}

SGS_TEST(class_statistics_summary) {
    ClassDataset ds = makeDataset();
    ClassStatistics stats = computeClassStatistics(ds);
    SGS_CHECK_EQ(stats.className, std::string("计科1班"));
    SGS_CHECK_EQ(stats.studentCount, 5);
    SGS_CHECK_EQ(stats.gradedStudentCount, 5);
    SGS_CHECK_EQ(stats.overallGraded, 14);
    SGS_CHECK_EQ(stats.overallPass, 14);
    SGS_CHECK_EQ(stats.overallFail, 0);
    SGS_CHECK_NEAR(stats.overallPassRate, 100.0, 1e-9);
    SGS_CHECK_NEAR(stats.overallHighest, 90.0, 1e-9);
    SGS_CHECK_NEAR(stats.overallLowest, 60.0, 1e-9);
    SGS_CHECK_NEAR(stats.overallAverage, 1135.0 / 14.0, 1e-9);
    SGS_CHECK_NEAR(stats.averageOfStudentTotals, 227.0, 1e-9);

    SGS_CHECK_EQ(stats.subjects.size(), size_t(3));
    const SubjectStat& math = stats.subjects[0];
    SGS_CHECK_EQ(math.subject, std::string("数学"));
    SGS_CHECK_EQ(math.graded, 5);
    SGS_CHECK_EQ(math.missing, 0);
    SGS_CHECK_NEAR(math.average, 82.0, 1e-9);
    SGS_CHECK_NEAR(math.highest, 90.0, 1e-9);
    SGS_CHECK_NEAR(math.lowest, 70.0, 1e-9);
    SGS_CHECK_EQ(math.passCount, 5);
    SGS_CHECK_EQ(math.failCount, 0);
    SGS_CHECK_NEAR(math.passRate, 100.0, 1e-9);

    const SubjectStat& physics = stats.subjects[2];
    SGS_CHECK_EQ(physics.subject, std::string("物理"));
    SGS_CHECK_EQ(physics.graded, 4);
    SGS_CHECK_EQ(physics.missing, 1);
    SGS_CHECK_NEAR(physics.average, 82.5, 1e-9);
    SGS_CHECK_NEAR(physics.highest, 90.0, 1e-9);
    SGS_CHECK_NEAR(physics.lowest, 80.0, 1e-9);
}

SGS_TEST(score_distribution_buckets) {
    ClassDataset ds = makeDataset();
    auto dist = computeScoreDistribution(ds);
    SGS_CHECK_EQ(dist.size(), size_t(5));
    // 平均分: 赵六 90 优秀; 张三 85、李四 80、王五 80 良好; 孙七 65 及格
    SGS_CHECK_EQ(dist[0].count, 1);
    SGS_CHECK_EQ(dist[1].count, 3);
    SGS_CHECK_EQ(dist[2].count, 0);
    SGS_CHECK_EQ(dist[3].count, 1);
    SGS_CHECK_EQ(dist[4].count, 0);
    SGS_CHECK_NEAR(dist[0].percent, 20.0, 1e-9);
    SGS_CHECK_NEAR(dist[1].percent, 60.0, 1e-9);
    SGS_CHECK_NEAR(dist[3].percent, 20.0, 1e-9);
}

SGS_TEST(score_distribution_ignores_ungraded_students) {
    ClassDataset ds = makeDataset();
    // 新增一名没有任何成绩的学生，不计入分布参与人数
    ds.students.emplace_back("S2301006", "h", "周八", "男", "2023", "计科1班", "");
    auto dist = computeScoreDistribution(ds);
    SGS_CHECK_EQ(dist[0].count, 1);
    SGS_CHECK_EQ(dist[1].count, 3);
    SGS_CHECK_EQ(dist[3].count, 1);
    SGS_CHECK_NEAR(dist[1].percent, 60.0, 1e-9);
}

SGS_TEST(statistics_on_empty_dataset) {
    ClassDataset ds;
    ClassStatistics stats = computeClassStatistics(ds);
    SGS_CHECK_EQ(stats.studentCount, 0);
    SGS_CHECK_EQ(stats.gradedStudentCount, 0);
    SGS_CHECK_EQ(stats.overallGraded, 0);
    SGS_CHECK_NEAR(stats.overallAverage, 0.0, 1e-9);
    SGS_CHECK_NEAR(stats.overallPassRate, 0.0, 1e-9);
    SGS_CHECK_NEAR(stats.averageOfStudentTotals, 0.0, 1e-9);
    for (const auto& bucket : computeScoreDistribution(ds)) {
        SGS_CHECK_EQ(bucket.count, 0);
        SGS_CHECK_NEAR(bucket.percent, 0.0, 1e-9);
    }
    SGS_CHECK(computeClassRanking(ds, RankSort::ByTotal).empty());
}

SGS_TEST(student_summary_ranking_and_subject_positions) {
    ClassDataset ds = makeDataset();
    StudentSummary summary = computeStudentSummary(ds, "S2301001");
    SGS_CHECK_EQ(summary.studentNo, std::string("S2301001"));
    SGS_CHECK_EQ(summary.name, std::string("张三"));
    SGS_CHECK_EQ(summary.classSize, 5);
    SGS_CHECK_EQ(summary.gradedCount, 3);
    SGS_CHECK_NEAR(summary.total, 255.0, 1e-9);
    SGS_CHECK_NEAR(summary.average, 85.0, 1e-9);
    SGS_CHECK_NEAR(summary.gpa, 33.1 / 9.0, 1e-9);
    SGS_CHECK_EQ(summary.totalRank, 2);
    SGS_CHECK_EQ(summary.averageRank, 2);

    SGS_CHECK_EQ(summary.subjects.size(), size_t(3));
    SGS_CHECK_EQ(summary.subjects[0].subject, std::string("数学"));
    SGS_CHECK_NEAR(summary.subjects[0].classAverage, 82.0, 1e-9);
    SGS_CHECK_EQ(summary.subjects[0].rank, 1);
    SGS_CHECK_EQ(summary.subjects[0].gradedCount, 5);
    SGS_CHECK_EQ(summary.subjects[2].subject, std::string("物理"));
    SGS_CHECK_EQ(summary.subjects[2].rank, 2);
    SGS_CHECK_EQ(summary.subjects[2].gradedCount, 4);
    SGS_CHECK_NEAR(summary.subjects[2].classAverage, 82.5, 1e-9);
}

SGS_TEST(student_summary_handles_missing_score) {
    ClassDataset ds = makeDataset();
    StudentSummary summary = computeStudentSummary(ds, "S2301005");
    SGS_CHECK_EQ(summary.gradedCount, 2);
    SGS_CHECK_NEAR(summary.total, 130.0, 1e-9);
    SGS_CHECK_NEAR(summary.average, 65.0, 1e-9);
    SGS_CHECK_NEAR(summary.gpa, 11.0 / 7.0, 1e-9);
    SGS_CHECK_EQ(summary.totalRank, 5);
    SGS_CHECK(!summary.subjects[2].score.has_value());
    SGS_CHECK_EQ(summary.subjects[2].rank, 0);
}

SGS_TEST(student_summary_unknown_student_throws) {
    ClassDataset ds = makeDataset();
    SGS_CHECK_THROWS(computeStudentSummary(ds, "S9999999"),
                     ValidationException);
}

SGS_TEST(class_statistics_median_stddev_and_excellent_rate) {
    ClassDataset ds = makeDataset();
    ClassStatistics stats = computeClassStatistics(ds);
    // 数学 90,80,80,90,70：中位数 80，总体标准差 sqrt(56)≈7.4833，优秀 2 人
    const SubjectStat& math = stats.subjects[0];
    SGS_CHECK_NEAR(math.median, 80.0, 1e-9);
    SGS_CHECK_NEAR(math.stdDev, std::sqrt(56.0), 1e-9);
    SGS_CHECK_EQ(math.excellentCount, 2);
    SGS_CHECK_NEAR(math.excellentRate, 40.0, 1e-9);
    // 物理 80,80,80,90（4 个成绩，偶数样本）：中位数 (80+80)/2 = 80，
    // 标准差 sqrt(18.75)≈4.3301，优秀 1 人
    const SubjectStat& physics = stats.subjects[2];
    SGS_CHECK_NEAR(physics.median, 80.0, 1e-9);
    SGS_CHECK_NEAR(physics.stdDev, std::sqrt(18.75), 1e-9);
    SGS_CHECK_EQ(physics.excellentCount, 1);
    SGS_CHECK_NEAR(physics.excellentRate, 25.0, 1e-9);
    // 全班 14 条成绩中 ≥90 分共 4 条
    SGS_CHECK_EQ(stats.overallExcellent, 4);
    SGS_CHECK_NEAR(stats.overallExcellentRate, 4 * 100.0 / 14.0, 1e-9);
}

SGS_TEST(class_statistics_single_score_has_zero_stddev) {
    ClassDataset ds;
    ds.className = "单人班";
    ds.subjects = {Subject("数学", 2.0)};
    ds.students = {
        Student("S1", "h", "独苗", "男", "2023", "单人班", "")};
    ds.grades = {{{"S1", "数学"}, 77.0}};
    ClassStatistics stats = computeClassStatistics(ds);
    SGS_CHECK_EQ(stats.subjects.size(), size_t(1));
    const SubjectStat& item = stats.subjects[0];
    SGS_CHECK_NEAR(item.median, 77.0, 1e-9);
    SGS_CHECK_NEAR(item.stdDev, 0.0, 1e-9);
    SGS_CHECK_EQ(item.excellentCount, 0);
    SGS_CHECK_NEAR(item.excellentRate, 0.0, 1e-9);
    SGS_CHECK_EQ(stats.overallExcellent, 0);
    SGS_CHECK_NEAR(stats.overallExcellentRate, 0.0, 1e-9);
}

SGS_TEST(class_statistics_missing_scores_have_zero_new_metrics) {
    ClassDataset ds;
    ds.className = "空成绩班";
    ds.subjects = {Subject("数学", 2.0)};
    ds.students = {
        Student("S1", "h", "甲", "男", "2023", "空成绩班", "")};
    ClassStatistics stats = computeClassStatistics(ds);
    const SubjectStat& item = stats.subjects[0];
    SGS_CHECK_EQ(item.graded, 0);
    SGS_CHECK_NEAR(item.median, 0.0, 1e-9);
    SGS_CHECK_NEAR(item.stdDev, 0.0, 1e-9);
    SGS_CHECK_EQ(item.excellentCount, 0);
    SGS_CHECK_NEAR(item.excellentRate, 0.0, 1e-9);
    SGS_CHECK_EQ(stats.overallExcellent, 0);
    SGS_CHECK_NEAR(stats.overallExcellentRate, 0.0, 1e-9);
}
