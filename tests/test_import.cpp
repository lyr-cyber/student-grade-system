#include <filesystem>

#include "GradeSystem.h"
#include "storage.h"
#include "test_framework.h"

using namespace sgs;

namespace {

// 在临时目录中启动一个完整的 GradeSystem（首次运行自动生成演示数据），
// 用于对批量导入做端到端验证，用例结束后自动清理临时目录。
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

    std::string writeImportFile(const std::string& name,
                                const std::vector<std::string>& lines) const {
        std::string path = (dir / "import" / name).string();
        storage::writeLines(path, lines);
        return path;
    }
};

}  // namespace

SGS_TEST(import_grades_accepts_quoted_matrix_fields) {
    TempSystem env("import_quoted_matrix");
    std::string path = env.writeImportFile(
        "quoted_matrix.txt",
        {"\"学号\",\"姓名\",\"语文\",\"数学\"",
         "\"S2301001\",\"张伟\",\"95.5\",\"88.0\""});
    ImportResult result = env.system.importGrades(path, false);
    SGS_CHECK(result.applied);
    SGS_CHECK_EQ(result.totalRows, 1);
    SGS_CHECK_EQ(result.validRows, 1);
    SGS_CHECK_EQ(result.errors.size(), size_t(0));
    auto chinese = env.system.gradeOf("S2301001", "语文");
    auto math = env.system.gradeOf("S2301001", "数学");
    SGS_CHECK(chinese.has_value());
    SGS_CHECK(math.has_value());
    if (chinese) SGS_CHECK_NEAR(*chinese, 95.5, 1e-9);
    if (math) SGS_CHECK_NEAR(*math, 88.0, 1e-9);
}

SGS_TEST(import_grades_accepts_quoted_detail_fields) {
    TempSystem env("import_quoted_detail");
    // 逗号分隔的明细格式，每个字段都带引号
    std::string path = env.writeImportFile(
        "quoted_detail.txt",
        {"\"学号\",\"科目\",\"成绩\"",
         "\"S2301002\",\"英语\",\"91.0\""});
    ImportResult result = env.system.importGrades(path, false);
    SGS_CHECK(result.applied);
    SGS_CHECK_EQ(result.validRows, 1);
    SGS_CHECK_EQ(result.errors.size(), size_t(0));
    auto english = env.system.gradeOf("S2301002", "英语");
    SGS_CHECK(english.has_value());
    if (english) SGS_CHECK_NEAR(*english, 91.0, 1e-9);
}

SGS_TEST(import_grades_still_reports_unknown_student) {
    TempSystem env("import_unknown_student");
    std::string path = env.writeImportFile(
        "bad_row.txt",
        {"\"学号\",\"科目\",\"成绩\"",
         "\"S9999999\",\"语文\",\"90.0\""});
    ImportResult result = env.system.importGrades(path, false);
    SGS_CHECK(!result.applied);
    SGS_CHECK_EQ(result.errors.size(), size_t(1));
    SGS_CHECK(result.errors[0].find("学号不存在") != std::string::npos);
}
