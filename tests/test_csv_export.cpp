#include <filesystem>

#include "GradeSystem.h"
#include "Report.h"
#include "parse.h"
#include "storage.h"
#include "test_framework.h"

using namespace sgs;

namespace {

struct TempSystem {
    std::filesystem::path dir;
    GradeSystem system;

    explicit TempSystem(const std::string& name)
        : dir(std::filesystem::temp_directory_path() / "sgs_unit_tests" / name),
          system(dir.string()) {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir, ec);
        system.initialize();
        system.login("admin", "admin123");
    }

    ~TempSystem() {
        system.shutdown();
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
};

}  // namespace

SGS_TEST(csv_export_has_expected_matrix_format) {
    TempSystem env("csv_export_format");
    // 删除一门成绩，验证导出时该单元格为空
    env.system.deleteGrade("S2301001", "化学");

    std::string csvPath =
        report::exportClassGradesCsv(env.system, "计算机2301");
    SGS_CHECK(csvPath.size() > 4 &&
              csvPath.substr(csvPath.size() - 4) == ".csv");
    SGS_CHECK(storage::fileExists(csvPath));

    std::vector<std::string> lines = storage::readLines(csvPath);
    // 表头 + 计算机2301 的 6 名学生
    SGS_CHECK_EQ(lines.size(), size_t(7));

    auto header = parse::splitRow(lines[0]);
    SGS_CHECK_EQ(header.size(), size_t(7));
    SGS_CHECK_EQ(header[0], std::string("学号"));
    SGS_CHECK_EQ(header[1], std::string("姓名"));
    SGS_CHECK_EQ(header[2], std::string("语文"));
    SGS_CHECK_EQ(header[6], std::string("化学"));

    auto first = parse::splitRow(lines[1]);
    SGS_CHECK_EQ(first.size(), size_t(7));
    SGS_CHECK_EQ(first[0], std::string("S2301001"));
    SGS_CHECK_EQ(first[1], std::string("张伟"));
    SGS_CHECK_EQ(first[2], std::string("88.0"));
    SGS_CHECK_EQ(first[6], std::string(""));  // 已删除的化学成绩 → 空单元格
}

SGS_TEST(csv_export_can_be_reimported) {
    TempSystem env("csv_export_reimport");
    env.system.deleteGrade("S2301001", "化学");
    std::string csvPath =
        report::exportClassGradesCsv(env.system, "计算机2301");

    // 模拟用户在导出文件上修改一个成绩后重新导入
    std::vector<std::string> lines = storage::readLines(csvPath);
    SGS_CHECK_EQ(lines.size(), size_t(7));
    auto first = parse::splitRow(lines[1]);
    SGS_CHECK_EQ(first.size(), size_t(7));
    first[2] = "90.5";  // 张伟语文 88.0 → 90.5
    lines[1] = parse::joinRow(first, ',');

    std::string editedPath = (env.dir / "import" / "edited.csv").string();
    storage::writeLines(editedPath, lines);

    ImportResult result = env.system.importGrades(editedPath, false);
    SGS_CHECK(result.applied);
    SGS_CHECK_EQ(result.errors.size(), size_t(0));
    SGS_CHECK_EQ(result.validRows, 6);

    auto chinese = env.system.gradeOf("S2301001", "语文");
    SGS_CHECK(chinese.has_value());
    if (chinese) SGS_CHECK_NEAR(*chinese, 90.5, 1e-9);

    // 导出时的空单元格导入后仍为“不录入”，不会覆盖出已有成绩
    SGS_CHECK(!env.system.gradeOf("S2301001", "化学").has_value());

    // 未修改的其他成绩保持原值
    auto math = env.system.gradeOf("S2301001", "数学");
    SGS_CHECK(math.has_value());
    if (math) SGS_CHECK_NEAR(*math, 92.0, 1e-9);
}

SGS_TEST(csv_export_quotes_special_field_values) {
    TempSystem env("csv_export_quotes");
    // 新建一个带逗号的班级名称，验证导出时字段会被引号包裹且可正确解析
    env.system.adminUpdateStudent("S2301001", "张伟", "男", "2023级",
                                  "计算机,2301", "13900000001");
    std::string csvPath =
        report::exportClassGradesCsv(env.system, "计算机,2301");
    std::vector<std::string> lines = storage::readLines(csvPath);
    SGS_CHECK_EQ(lines.size(), size_t(2));
    auto header = parse::splitRow(lines[0]);
    SGS_CHECK_EQ(header.size(), size_t(7));
    SGS_CHECK_EQ(header[0], std::string("学号"));
    SGS_CHECK_EQ(header[2], std::string("语文"));
    auto row = parse::splitRow(lines[1]);
    SGS_CHECK_EQ(row[0], std::string("S2301001"));
    SGS_CHECK_EQ(row[1], std::string("张伟"));
    SGS_CHECK_EQ(row[2], std::string("88.0"));
}
