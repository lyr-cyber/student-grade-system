#include "GradeSystem.h"

#include "storage.h"
#include "utils.h"

namespace sgs {

namespace {

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() &&
           text.compare(0, prefix.size(), prefix) == 0;
}

}  // namespace

std::string GradeSystem::uniqueBackupName(
    const std::string& prefix) const {
    std::string base = prefix + "_" + util::nowFileStamp();
    std::string candidate = base;
    int suffix = 1;
    while (storage::directoryExists(backupDir_ + "/" + candidate)) {
        candidate = base + "_" + std::to_string(suffix++);
    }
    return candidate;
}

void GradeSystem::copyDataFilesTo(const std::string& targetDir) const {
    const std::vector<std::string> files = {
        "users.txt", "subjects.txt", "grades.txt",
        "login_records.txt", "operation.log",
    };
    for (const auto& file : files) {
        std::string source = dataDir_ + "/" + file;
        if (!storage::fileExists(source)) continue;
        if (!storage::copyFile(source, targetDir + "/" + file)) {
            throw AppException("备份文件失败：" + file);
        }
    }
}

std::string GradeSystem::createBackup() {
    requireAdmin();
    std::string name = uniqueBackupName("backup");
    std::string dir = backupDir_ + "/" + name;
    if (!storage::ensureDir(dir)) {
        throw AppException("无法创建备份目录：" + dir);
    }
    copyDataFilesTo(dir);
    logAction("创建数据备份", name);
    return dir;
}

std::vector<std::string> GradeSystem::listBackups() const {
    requireAdmin();
    std::vector<std::string> all = storage::listSubdirectories(backupDir_);
    std::vector<std::string> result;
    for (const auto& name : all) {
        if (startsWith(name, "backup_")) result.push_back(name);
    }
    return result;
}

void GradeSystem::restoreBackup(const std::string& backupName) {
    requireAdmin();
    if (backupName.empty() || backupName.find('/') != std::string::npos ||
        backupName.find('\\') != std::string::npos ||
        !startsWith(backupName, "backup_")) {
        throw ValidationException("备份名称不合法");
    }
    std::string dir = backupDir_ + "/" + backupName;
    if (!storage::directoryExists(dir)) {
        throw ValidationException("备份不存在：" + backupName);
    }
    std::string backupUsers = dir + "/users.txt";
    if (!storage::fileExists(backupUsers)) {
        throw ValidationException("该备份缺少用户数据，无法恢复");
    }

    bool hasCurrentAdmin = false;
    for (const auto& line : storage::readLines(backupUsers)) {
        std::vector<std::string> fields = util::split(line, '|');
        if (fields.size() >= 2 && fields[0] == "ADMIN" &&
            fields[1] == sessionAccount_) {
            hasCurrentAdmin = true;
            break;
        }
    }
    if (!hasCurrentAdmin) {
        throw ValidationException(
            "备份中不包含当前管理员账号，已拒绝恢复");
    }

    createBackup();

    const std::vector<std::string> files = {
        "users.txt", "subjects.txt", "grades.txt",
        "login_records.txt", "operation.log",
    };
    for (const auto& file : files) {
        std::string source = dir + "/" + file;
        if (!storage::fileExists(source)) continue;
        if (!storage::copyFile(source, dataDir_ + "/" + file)) {
            throw AppException("恢复文件失败：" + file);
        }
    }

    loadAll();
    operationLog_.load();
    if (findAdmin(sessionAccount_) == nullptr) {
        sessionAccount_.clear();
        sessionRole_ = Role::Unknown;
        throw AuthException("恢复完成，但当前账号不存在，请重新登录");
    }
    logAction("恢复数据备份", backupName);
}

}
