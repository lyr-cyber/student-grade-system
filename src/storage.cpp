#include "storage.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <sys/types.h>

#include <dirent.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif

namespace sgs {
namespace storage {

namespace {

// 原子写入用的临时文件与目标文件放在同一目录，保证改名不跨文件系统
std::string tempSiblingPath(const std::string& path) {
    return path + ".tmp";
}

// 用临时文件原子替换目标文件：写入中途失败时原文件保持完整，不会残留半截数据
bool replaceWithTemp(const std::string& tempPath, const std::string& path) {
    std::error_code ec;
    std::filesystem::rename(tempPath, path, ec);
    if (!ec) return true;
    // 个别文件系统不支持覆盖式改名：删除旧文件后再重试一次
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::rename(tempPath, path, ec);
    if (ec) {
        std::filesystem::remove(tempPath, ignored);
        return false;
    }
    return true;
}

}  // namespace

bool ensureDir(const std::string& path) {
    if (path.empty() || path == "." || path == ".." || path == "/") {
        return true;
    }
    if (directoryExists(path)) return true;
    if (path.size() == 2 && path[1] == ':') return true;

    size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos && slash > 0) {
        std::string parent = path.substr(0, slash);
        if (!ensureDir(parent)) return false;
    }

#ifdef _WIN32
    int rc = _mkdir(path.c_str());
#else
    int rc = mkdir(path.c_str(), 0755);
#endif
    if (rc == 0) return true;
    return errno == EEXIST;
}

bool fileExists(const std::string& path) {
    struct stat info{};
    if (stat(path.c_str(), &info) != 0) return false;
    return (info.st_mode & S_IFMT) == S_IFREG;
}

bool directoryExists(const std::string& path) {
    struct stat info{};
    if (stat(path.c_str(), &info) != 0) return false;
    return (info.st_mode & S_IFMT) == S_IFDIR;
}

std::vector<std::string> readLines(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw AppException("无法打开文件：" + path);
    }
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line = line.substr(3);
        }
        lines.push_back(line);
    }
    return lines;
}

bool writeLines(const std::string& path,
                const std::vector<std::string>& lines) {
    const std::string tempPath = tempSiblingPath(path);
    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    for (const auto& line : lines) {
        out << line << '\n';
    }
    out.flush();
    const bool written = static_cast<bool>(out);
    out.close();
    if (!written) {
        std::error_code ec;
        std::filesystem::remove(tempPath, ec);
        return false;
    }
    return replaceWithTemp(tempPath, path);
}

void writeTextFile(const std::string& path, const std::string& content,
                   bool withBom) {
    const std::string tempPath = tempSiblingPath(path);
    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw AppException("无法创建文件：" + path);
    }
    if (withBom) {
        out << "\xEF\xBB\xBF";
    }
    out << content;
    out.flush();
    if (!out) {
        out.close();
        std::error_code ec;
        std::filesystem::remove(tempPath, ec);
        throw AppException("写入文件失败：" + path);
    }
    out.close();
    if (!replaceWithTemp(tempPath, path)) {
        throw AppException("写入文件失败：" + path);
    }
}

void appendLine(const std::string& path, const std::string& line) {
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) {
        throw AppException("无法写入文件：" + path);
    }
    out << line << '\n';
    out.flush();
}

bool removeFile(const std::string& path) {
    if (!fileExists(path)) return true;
    return std::remove(path.c_str()) == 0;
}

bool copyFile(const std::string& from, const std::string& to) {
    std::ifstream in(from, std::ios::binary);
    if (!in) return false;
    // 先复制到临时文件，成功后再原子替换目标文件：
    // 读取或写入中途失败时，目标文件保持原内容不变（备份恢复时尤为重要）
    const std::string tempPath = tempSiblingPath(to);
    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << in.rdbuf();
    out.flush();
    const bool copied = static_cast<bool>(out) && static_cast<bool>(in);
    out.close();
    if (!copied) {
        std::error_code ec;
        std::filesystem::remove(tempPath, ec);
        return false;
    }
    return replaceWithTemp(tempPath, to);
}

static std::string lowerCopy(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::vector<std::string> listFileNames(const std::string& dir,
                                       const std::string& suffix) {
    std::vector<std::string> names;
    DIR* handle = opendir(dir.c_str());
    if (handle == nullptr) return names;
    std::string suffixLower = lowerCopy(suffix);
    struct dirent* entry = nullptr;
    while ((entry = readdir(handle)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        std::string full = dir + "/" + name;
        if (!fileExists(full)) continue;
        if (!suffixLower.empty()) {
            std::string nameLower = lowerCopy(name);
            if (nameLower.size() < suffixLower.size() ||
                nameLower.compare(nameLower.size() - suffixLower.size(),
                                  suffixLower.size(), suffixLower) != 0) {
                continue;
            }
        }
        names.push_back(name);
    }
    closedir(handle);
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> listSubdirectories(const std::string& dir) {
    std::vector<std::string> names;
    DIR* handle = opendir(dir.c_str());
    if (handle == nullptr) return names;
    struct dirent* entry = nullptr;
    while ((entry = readdir(handle)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        if (directoryExists(dir + "/" + name)) {
            names.push_back(name);
        }
    }
    closedir(handle);
    std::sort(names.begin(), names.end());
    return names;
}

}
}
