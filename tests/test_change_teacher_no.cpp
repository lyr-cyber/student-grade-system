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

SGS_TEST(change_teacher_no_migrates_login_and_logs) {
    TempSystem env("change_teacher_no");
    // 先以该教师登录一次，产生登录记录与操作日志
    env.system.logout();
    SGS_CHECK(env.system.login("T001", "teacher123") != nullptr);
    env.system.logout();
    SGS_CHECK(env.system.login("admin", "admin123") != nullptr);

    env.system.changeTeacherNo("T001", "T900");

    // 教师记录本身：旧工号失效，新工号保留原信息
    SGS_CHECK(env.system.findTeacher("T001") == nullptr);
    const Teacher* moved = env.system.findTeacher("T900");
    SGS_CHECK(moved != nullptr);
    if (moved != nullptr) {
        SGS_CHECK_EQ(moved->name(), std::string("王建国"));
        SGS_CHECK_EQ(moved->managedClass(), std::string("计算机2301"));
    }

    // 管理班级按班级名关联，不受工号修改影响
    const Teacher* head = env.system.teacherOfClass("计算机2301");
    SGS_CHECK(head != nullptr);
    if (head != nullptr) {
        SGS_CHECK_EQ(head->teacherNo(), std::string("T900"));
    }

    // 登录记录迁移到新工号
    SGS_CHECK(env.system.loginHistory("T001").empty());
    SGS_CHECK(!env.system.loginHistory("T900").empty());

    // 操作日志：历史记录改挂到新工号，并新增一条“修改工号”记录
    auto teacherLogs = env.system.searchVisibleLogs("", "T900", "");
    SGS_CHECK(!teacherLogs.empty());
    auto renameLogs = env.system.searchVisibleLogs("修改工号", "", "");
    SGS_CHECK(!renameLogs.empty());

    // 新工号可以登录，旧工号登录失败
    env.system.logout();
    SGS_CHECK_THROWS(env.system.login("T001", "teacher123"), AuthException);
    SGS_CHECK(env.system.login("T900", "teacher123") != nullptr);
}

SGS_TEST(change_teacher_no_persists_across_restart) {
    TempSystem env("change_teacher_no_persist");
    env.system.changeTeacherNo("T002", "T902");
    env.system.logout();
    env.system.shutdown();

    // 重新加载同一数据目录，确认磁盘上的数据已同步更新
    GradeSystem reloaded(env.dir.string());
    reloaded.initialize();
    SGS_CHECK(reloaded.findTeacher("T002") == nullptr);
    const Teacher* moved = reloaded.findTeacher("T902");
    SGS_CHECK(moved != nullptr);
    if (moved != nullptr) {
        SGS_CHECK_EQ(moved->managedClass(), std::string("计算机2302"));
    }
    SGS_CHECK(reloaded.login("T902", "teacher123") != nullptr);
    reloaded.shutdown();
}

SGS_TEST(change_teacher_no_validates_input) {
    TempSystem env("change_teacher_no_validation");
    // 与原工号相同
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "T001"),
                     ValidationException);
    // 工号格式非法：过短、含非法字符
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "ab"),
                     ValidationException);
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "T0!1"),
                     ValidationException);
    // 新工号与已有账号冲突（教师、学生、管理员）
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "T002"),
                     ValidationException);
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "S2301001"),
                     ValidationException);
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T001", "admin"),
                     ValidationException);
    // 原工号不存在
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T999", "T900"),
                     ValidationException);
    // 校验失败的调用不应改动任何数据
    SGS_CHECK(env.system.findTeacher("T001") != nullptr);
    const Teacher* head = env.system.teacherOfClass("计算机2301");
    SGS_CHECK(head != nullptr && head->teacherNo() == "T001");
}

SGS_TEST(change_teacher_no_requires_admin) {
    TempSystem env("change_teacher_no_permission");
    env.system.logout();
    SGS_CHECK(env.system.login("T001", "teacher123") != nullptr);
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T002", "T900"),
                     PermissionException);
    SGS_CHECK(env.system.findTeacher("T002") != nullptr);
    env.system.logout();
    SGS_CHECK(env.system.login("S2301001", "123456") != nullptr);
    SGS_CHECK_THROWS(env.system.changeTeacherNo("T002", "T900"),
                     PermissionException);
    SGS_CHECK(env.system.findTeacher("T002") != nullptr);
}
