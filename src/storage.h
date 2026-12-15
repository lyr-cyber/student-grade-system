#pragma once

#include "common.h"

namespace sgs {
namespace storage {

bool ensureDir(const std::string& path);
bool fileExists(const std::string& path);
bool directoryExists(const std::string& path);

std::vector<std::string> readLines(const std::string& path);
bool writeLines(const std::string& path,
                const std::vector<std::string>& lines);
void writeTextFile(const std::string& path, const std::string& content,
                   bool withBom = false);
void appendLine(const std::string& path, const std::string& line);
bool removeFile(const std::string& path);
bool copyFile(const std::string& from, const std::string& to);

std::vector<std::string> listFileNames(const std::string& dir,
                                       const std::string& suffix = "");
std::vector<std::string> listSubdirectories(const std::string& dir);

}
}
