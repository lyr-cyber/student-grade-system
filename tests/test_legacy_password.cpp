#include <filesystem>

#include "GradeSystem.h"
#include "storage.h"
#include "test_framework.h"
#include "utils.h"

using namespace sgs;

namespace {

// 在 users.txt 中查找指定账号所在行
std::string findUserLine(const std::string& path, const std::string& account) {
    for (const auto& line : storage::readLines(path)) {
        std::vector<std::string> fields = util::split(line, '|');
        if (fields.size() >= 3 && fields[1] == account) return line;
    }
    return "";
}

}  // namespace

SGS_TEST(login_upgrades_legacy_password_hash) {
    namespace fs = std::filesystem;
    fs::path dir =
        fs::temp_directory_path() / "sgs_unit_tests" / "legacy_password";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    {
        // 第一次初始化：生成演示数据（此时为新版 v2 哈希）
        GradeSystem setup(dir.string());
        setup.initialize();
        setup.shutdown();
    }

    // 把 admin 的密码哈希改写为旧版格式 <salt>$<fnv1a 迭代哈希>，
    // 模拟升级前遗留的数据文件
    const std::string usersPath = (dir / "data" / "users.txt").string();
    std::vector<std::string> lines = storage::readLines(usersPath);
    const std::string salt = "0123456789abcdef";
    const std::string legacyHash =
        salt + "$" + util::hashPassword("admin123", salt);
    for (auto& line : lines) {
        std::vector<std::string> fields = util::split(line, '|');
        if (fields.size() == 5 && fields[0] == "ADMIN" &&
            fields[1] == "admin") {
            fields[2] = legacyHash;
            line = util::join(fields, "|");
        }
    }
    storage::writeLines(usersPath, lines);

    GradeSystem system(dir.string());
    system.initialize();
    // 旧版哈希同样可以登录，错误密码仍然被拒绝
    SGS_CHECK_THROWS(system.login("admin", "wrong123"), AuthException);
    const User* user = system.login("admin", "admin123");
    SGS_CHECK(user != nullptr);
    SGS_CHECK(user != nullptr &&
              !util::isLegacyPasswordHash(user->passwordHash()));
    system.shutdown();

    // 登录成功后，数据文件中的哈希应已被透明改写为新版 v2 格式
    const std::string newLine = findUserLine(usersPath, "admin");
    SGS_CHECK(newLine.find("|v2$") != std::string::npos);
    std::vector<std::string> fields = util::split(newLine, '|');
    SGS_CHECK_EQ(fields.size(), size_t(5));
    if (fields.size() == 5) {
        SGS_CHECK(util::verifyPassword("admin123", fields[2]));
    }

    fs::remove_all(dir, ec);
}
