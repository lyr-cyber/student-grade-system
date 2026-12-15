#pragma once

#include "common.h"

namespace sgs {
namespace util {

std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char delim);
std::string join(const std::vector<std::string>& parts, const std::string& sep);
std::string toLower(std::string s);

bool tryParseDouble(const std::string& s, double& out);
bool tryParseInt(const std::string& s, int& out);

std::string formatDouble(double value, int precision = 2);

std::string nowTimestamp();
std::string nowFileStamp();

size_t displayWidth(const std::string& utf8);
std::string padRight(const std::string& s, size_t width);
std::string padLeft(const std::string& s, size_t width);
std::string truncateDisplay(const std::string& s, size_t maxWidth);
std::string repeatText(const std::string& s, size_t times);

void configureConsole();
void clearScreen();
void pause();
void showTitle(const std::string& title);
void showLine(char c = '-', int width = 78);
void showInfo(const std::string& msg);
void showSuccess(const std::string& msg);
void showWarning(const std::string& msg);
void showError(const std::string& msg);

std::string readLine(const std::string& prompt, bool allowEmpty = true);
std::string readPassword(const std::string& prompt);
std::string readRequired(const std::string& prompt, const std::string& fieldName,
                         size_t maxBytes = 60);
int readInt(const std::string& prompt, int minValue, int maxValue);
double readDouble(const std::string& prompt, double minValue, double maxValue);
bool readYesNo(const std::string& prompt, bool defaultYes = false);
std::string readGender(const std::string& prompt = "请选择性别");

// 密码哈希
//   新版格式：v2$<16位十六进制盐>$<64位十六进制哈希>，哈希为 20000 轮迭代 SHA-256
//   旧版格式：<盐>$<16位十六进制哈希>（FNV-1a 迭代），仅用于验证旧数据，
//             登录成功后由业务层自动升级为新版格式
std::string generateSalt();
std::string hashPassword(const std::string& password, const std::string& salt);
std::string hashPasswordV2(const std::string& password, const std::string& salt);
bool verifyPassword(const std::string& password, const std::string& stored);
bool isLegacyPasswordHash(const std::string& stored);
std::string makeStoredPassword(const std::string& password);

bool isValidAccount(const std::string& account);
bool isValidPhone(const std::string& phone);
bool isValidName(const std::string& name);
bool isValidPassword(const std::string& password);
bool containsPipe(const std::string& s);
std::string defaultPasswordFor(Role role);

}
}
