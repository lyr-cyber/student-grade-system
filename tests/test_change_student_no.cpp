#include <filesystem>

#include "GradeSystem.h"
#include "test_framework.h"

using namespace sgs;

namespace {

// 在临时目录中启动一个完整的 GradeSystem（首次运行自动生成演示数据），
// 用例结束后自动清理临时目录。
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

SGS_TEST(change_student_no_migrates_grades_and_login) {
    TempSystem env("change_student_no");
    // 先以该学生登录一次，产生登录记录与操作日志
    env.system.logout();
    SGS_CHECK(env.system.login("S2301001", "123456") != nullptr);
    env.system.logout();
    SGS_CHECK(env.system.login("admin", "admin123") != nullptr);

    env.system.changeStudentNo("S2301001", "S2309001");

    // 学生记录本身：旧学号失效，新学号保留原信息
    SGS_CHECK(env.system.findStudent("S2301001") == nullptr);
    const Student* moved = env.system.findStudent("S2309001");
    SGS_CHECK(moved != nullptr);
    if (moved != nullptr) {
        SGS_CHECK_EQ(moved->name(), std::string("张伟"));
        SGS_CHECK_EQ(moved->className(), std::string("计算机2301"));
    }

    // 成绩迁移：旧学号已不存在，新学号下成绩保持不变
    SGS_CHECK_THROWS(env.system.gradeOf("S2301001", "语文"),
                     ValidationException);
    auto chinese = env.system.gradeOf("S2309001", "语文");
    SGS_CHECK(chinese.has_value());
    if (chinese) SGS_CHECK_NEAR(*chinese, 88.0, 1e-9);
    auto math = env.system.gradeOf("S2309001", "数学");
    SGS_CHECK(math.has_value());
    if (math) SGS_CHECK_NEAR(*math, 92.0, 1e-9);

    // 登录记录迁移到新学号
    SGS_CHECK(env.system.loginHistory("S2301001").empty());
    SGS_CHECK(!env.system.loginHistory("S2309001").empty());

    // 操作日志：历史记录改挂到新学号，并新增一条“修改学号”记录
    auto studentLogs = env.system.searchVisibleLogs("", "S2309001", "");
    SGS_CHECK(!studentLogs.empty());
    auto renameLogs = env.system.searchVisibleLogs("修改学号", "", "");
    SGS_CHECK(!renameLogs.empty());

    // 新学号可以登录，旧学号登录失败
    env.system.logout();
    SGS_CHECK_THROWS(env.system.login("S2301001", "123456"), AuthException);
    SGS_CHECK(env.system.login("S2309001", "123456") != nullptr);
}

SGS_TEST(change_student_no_persists_across_restart) {
    TempSystem env("change_student_no_persist");
    env.system.changeStudentNo("S2301002", "S2309002");
    env.system.logout();
    env.system.shutdown();

    // 重新加载同一数据目录，确认磁盘上的数据已同步更新
    GradeSystem reloaded(env.dir.string());
    reloaded.initialize();
    SGS_CHECK(reloaded.findStudent("S2301002") == nullptr);
    SGS_CHECK(reloaded.findStudent("S2309002") != nullptr);
    SGS_CHECK(reloaded.login("S2309002", "123456") != nullptr);
    auto math = reloaded.gradeOf("S2309002", "数学");
    SGS_CHECK(math.has_value());
    if (math) SGS_CHECK_NEAR(*math, 88.0, 1e-9);
    reloaded.shutdown();
}

SGS_TEST(change_student_no_validates_input) {
    TempSystem env("change_student_no_validation");
    // 与原学号相同
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "S2301001"),
                     ValidationException);
    // 学号格式非法：过短、含非法字符
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "ab"),
                     ValidationException);
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "S2301!001"),
                     ValidationException);
    // 新学号与已有学生账号、教师账号冲突
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "S2301002"),
                     ValidationException);
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "T001"),
                     ValidationException);
    // 原学号不存在
    SGS_CHECK_THROWS(env.system.changeStudentNo("S9999999", "S2309001"),
                     ValidationException);
    // 校验失败的调用不应改动任何数据
    SGS_CHECK(env.system.findStudent("S2301001") != nullptr);
    SGS_CHECK(env.system.gradeOf("S2301001", "语文").has_value());
}

SGS_TEST(change_student_no_requires_admin) {
    TempSystem env("change_student_no_permission");
    env.system.logout();
    SGS_CHECK(env.system.login("T001", "teacher123") != nullptr);
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "S2309001"),
                     PermissionException);
    SGS_CHECK(env.system.findStudent("S2301001") != nullptr);
    env.system.logout();
    SGS_CHECK(env.system.login("S2301001", "123456") != nullptr);
    SGS_CHECK_THROWS(env.system.changeStudentNo("S2301001", "S2309001"),
                     PermissionException);
    SGS_CHECK(env.system.findStudent("S2301001") != nullptr);
}
