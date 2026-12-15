#include <filesystem>

#include "GradeSystem.h"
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

StudentRegistration makeStudent(const std::string& no, const std::string& name,
                                const std::string& className = "计算机2303",
                                const std::string& phone = "13900000000",
                                const std::string& password = "123456") {
    StudentRegistration reg;
    reg.studentNo = no;
    reg.name = name;
    reg.gender = "男";
    reg.gradeName = "2023级";
    reg.className = className;
    reg.phone = phone;
    reg.password = password;
    return reg;
}

TeacherRegistration makeTeacher(const std::string& no, const std::string& name,
                                const std::string& managedClass,
                                const std::string& phone = "13800000000",
                                const std::string& password = "teacher123") {
    TeacherRegistration reg;
    reg.teacherNo = no;
    reg.name = name;
    reg.managedClass = managedClass;
    reg.phone = phone;
    reg.password = password;
    return reg;
}

}  // namespace

SGS_TEST(batch_add_students_imports_valid_and_collects_failures) {
    TempSystem env("batch_add_students");
    std::vector<StudentRegistration> rows;
    rows.push_back(makeStudent("S2303001", "张三"));      // 0 合法
    rows.push_back(makeStudent("S2301001", "重复账号"));  // 1 与已有学生冲突
    rows.push_back(makeStudent("S2303002", "李四"));      // 2 合法
    rows.push_back(makeStudent("S2303001", "批内重复"));  // 3 与第 0 行冲突
    StudentRegistration badPhone = makeStudent("S2303003", "王五");
    badPhone.phone = "abc";                               // 4 联系方式非法
    rows.push_back(badPhone);
    StudentRegistration shortPwd = makeStudent("S2303004", "赵六");
    shortPwd.password = "123";                            // 5 初始密码过短
    rows.push_back(shortPwd);

    std::vector<std::pair<size_t, std::string>> failures;
    int added = env.system.addStudentsBatch(rows, failures);
    SGS_CHECK_EQ(added, 2);
    SGS_CHECK_EQ(failures.size(), size_t(4));
    if (failures.size() == 4) {
        SGS_CHECK_EQ(failures[0].first, size_t(1));
        SGS_CHECK(failures[0].second.find("账号已存在") != std::string::npos);
        SGS_CHECK_EQ(failures[1].first, size_t(3));
        SGS_CHECK(failures[1].second.find("账号已存在") != std::string::npos);
        SGS_CHECK_EQ(failures[2].first, size_t(4));
        SGS_CHECK(failures[2].second.find("联系方式") != std::string::npos);
        SGS_CHECK_EQ(failures[3].first, size_t(5));
        SGS_CHECK(failures[3].second.find("初始密码") != std::string::npos);
    }

    SGS_CHECK(env.system.findStudent("S2303001") != nullptr);
    SGS_CHECK(env.system.findStudent("S2303002") != nullptr);
    SGS_CHECK(env.system.findStudent("S2303003") == nullptr);
    SGS_CHECK(env.system.findStudent("S2303004") == nullptr);
    const Student* addedStudent = env.system.findStudent("S2303001");
    if (addedStudent != nullptr) {
        SGS_CHECK_EQ(addedStudent->name(), std::string("张三"));
    }
}

SGS_TEST(batch_add_students_persists_and_allows_login) {
    TempSystem env("batch_add_students_persist");
    std::vector<StudentRegistration> rows = {
        makeStudent("S2303010", "钱七"), makeStudent("S2303011", "孙八")};
    std::vector<std::pair<size_t, std::string>> failures;
    SGS_CHECK_EQ(env.system.addStudentsBatch(rows, failures), 2);
    SGS_CHECK(failures.empty());

    env.system.logout();
    SGS_CHECK(env.system.login("S2303010", "123456") != nullptr);
    env.system.logout();
    env.system.shutdown();

    // 重新加载数据目录：整批数据应已落盘，且可用默认密码登录
    GradeSystem reloaded(env.dir.string());
    reloaded.initialize();
    SGS_CHECK(reloaded.findStudent("S2303010") != nullptr);
    SGS_CHECK(reloaded.findStudent("S2303011") != nullptr);
    SGS_CHECK(reloaded.login("S2303011", "123456") != nullptr);
    reloaded.shutdown();
}

SGS_TEST(batch_add_teachers_imports_valid_and_collects_failures) {
    TempSystem env("batch_add_teachers");
    std::vector<TeacherRegistration> rows;
    rows.push_back(makeTeacher("T101", "刘老师", "计算机2303"));
    rows.push_back(makeTeacher("T001", "重复工号", "计算机2303"));  // 已存在
    rows.push_back(makeTeacher("T102", "陈老师", "计算机2304"));
    rows.push_back(makeTeacher("T103", "无班级", ""));  // 管理班级为空
    std::vector<std::pair<size_t, std::string>> failures;
    int added = env.system.addTeachersBatch(rows, failures);
    SGS_CHECK_EQ(added, 2);
    SGS_CHECK_EQ(failures.size(), size_t(2));
    if (failures.size() == 2) {
        SGS_CHECK_EQ(failures[0].first, size_t(1));
        SGS_CHECK(failures[0].second.find("账号已存在") != std::string::npos);
        SGS_CHECK_EQ(failures[1].first, size_t(3));
        SGS_CHECK(failures[1].second.find("管理班级") != std::string::npos);
    }
    SGS_CHECK(env.system.findTeacher("T101") != nullptr);
    SGS_CHECK(env.system.findTeacher("T102") != nullptr);
    SGS_CHECK(env.system.findTeacher("T103") == nullptr);
}

SGS_TEST(batch_add_students_requires_admin) {
    TempSystem env("batch_add_students_perm");
    env.system.logout();
    SGS_CHECK(env.system.login("T001", "teacher123") != nullptr);
    std::vector<StudentRegistration> rows = {makeStudent("S2303020", "周九")};
    std::vector<std::pair<size_t, std::string>> failures;
    SGS_CHECK_THROWS(env.system.addStudentsBatch(rows, failures),
                     PermissionException);
    SGS_CHECK(env.system.findStudent("S2303020") == nullptr);
    SGS_CHECK(failures.empty());
}

SGS_TEST(batch_add_handles_large_batch) {
    TempSystem env("batch_add_large");
    std::vector<StudentRegistration> rows;
    for (int i = 0; i < 50; ++i) {
        rows.push_back(makeStudent("B2303" + std::to_string(100 + i),
                                   "批量学生"));
    }
    std::vector<std::pair<size_t, std::string>> failures;
    int added = env.system.addStudentsBatch(rows, failures);
    SGS_CHECK_EQ(added, 50);
    SGS_CHECK(failures.empty());
    SGS_CHECK(env.system.findStudent("B2303100") != nullptr);
    SGS_CHECK(env.system.findStudent("B2303149") != nullptr);
}
