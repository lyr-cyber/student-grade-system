#include "utils.h"

#include "sha256.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <conio.h>
#include <io.h>
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace sgs {
namespace util {

std::string trim(const std::string& s) {
    size_t begin = 0;
    size_t end = s.size();
    while (begin < end &&
           static_cast<unsigned char>(s[begin]) <= 0x20) {
        ++begin;
    }
    while (end > begin &&
           static_cast<unsigned char>(s[end - 1]) <= 0x20) {
        --end;
    }
    return s.substr(begin, end - begin);
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : s) {
        if (c == delim) {
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

std::string join(const std::vector<std::string>& parts,
                 const std::string& sep) {
    std::ostringstream oss;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i != 0) oss << sep;
        oss << parts[i];
    }
    return oss.str();
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool tryParseDouble(const std::string& s, double& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    errno = 0;
    char* end = nullptr;
    double value = std::strtod(t.c_str(), &end);
    if (end == t.c_str() || *end != '\0' || errno == ERANGE ||!std::isfinite(value))
    {
        return false;
    }
    out = value;
    return true;
}

bool tryParseInt(const std::string& s, int& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    errno = 0;
    char* end = nullptr;
    long value = std::strtol(t.c_str(), &end, 10);
    if (end == t.c_str() || *end != '\0' || errno == ERANGE ||value < INT_MIN || value > INT_MAX) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

std::string formatDouble(double value, int precision) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << value;
    return oss.str();
}

static std::tm localTime(std::time_t t) {
    std::tm out{};
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

std::string nowTimestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm = localTime(t);
    char buffer[32] = {0};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm);
    return std::string(buffer);
}

std::string nowFileStamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm = localTime(t);
    char buffer[32] = {0};
    std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &tm);
    return std::string(buffer);
}

static bool isWideCodepoint(uint32_t cp) {
    return (cp >= 0x1100 && cp <= 0x115F) ||
           (cp >= 0x2E80 && cp <= 0xA4CF) ||
           (cp >= 0xAC00 && cp <= 0xD7A3) ||
           (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0xFE30 && cp <= 0xFE4F) ||
           (cp >= 0xFF00 && cp <= 0xFF60) ||
           (cp >= 0xFFE0 && cp <= 0xFFE6) ||
           (cp >= 0x20000 && cp <= 0x3FFFD);
}

static size_t decodeOne(const std::string& s, size_t pos, size_t& width) {
    unsigned char c = static_cast<unsigned char>(s[pos]);
    uint32_t cp = 0;
    size_t len = 1;
    if (c < 0x80) {
        cp = c;
        len = 1;
    } else if ((c & 0xE0) == 0xC0) {
        cp = c & 0x1F;
        len = 2;
    } else if ((c & 0xF0) == 0xE0) {
        cp = c & 0x0F;
        len = 3;
    } else if ((c & 0xF8) == 0xF0) {
        cp = c & 0x07;
        len = 4;
    } else {
        width = 1;
        return 1;
    }
    if (pos + len > s.size()) {
        width = 1;
        return 1;
    }
    for (size_t i = 1; i < len; ++i) {
        unsigned char cc = static_cast<unsigned char>(s[pos + i]);
        if ((cc & 0xC0) != 0x80) {
            width = 1;
            return 1;
        }
        cp = (cp << 6) | (cc & 0x3F);
    }
    width = isWideCodepoint(cp) ? 2 : 1;
    return len;
}

size_t displayWidth(const std::string& s) {
    size_t width = 0;
    size_t i = 0;
    while (i < s.size()) {
        size_t w = 1;
        size_t len = decodeOne(s, i, w);
        width += w;
        i += len;
    }
    return width;
}

std::string padRight(const std::string& s, size_t width) {
    size_t current = displayWidth(s);
    if (current >= width) return s;
    return s + std::string(width - current, ' ');
}

std::string padLeft(const std::string& s, size_t width) {
    size_t current = displayWidth(s);
    if (current >= width) return s;
    return std::string(width - current, ' ') + s;
}

std::string truncateDisplay(const std::string& s, size_t maxWidth) {
    size_t width = 0;
    size_t i = 0;
    while (i < s.size()) {
        size_t w = 1;
        size_t len = decodeOne(s, i, w);
        if (width + w > maxWidth) break;
        width += w;
        i += len;
    }
    return s.substr(0, i);
}

std::string repeatText(const std::string& s, size_t times) {
    std::string out;
    out.reserve(s.size() * times);
    for (size_t i = 0; i < times; ++i) out += s;
    return out;
}

static bool stdinIsTty() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(fileno(stdin)) != 0;
#endif
}

static bool stdoutIsTty() {
#ifdef _WIN32
    return _isatty(_fileno(stdout)) != 0;
#else
    return isatty(fileno(stdout)) != 0;
#endif
}

void configureConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

void clearScreen() {
    if (!stdoutIsTty()) return;
#ifdef _WIN32
    std::system("cls");
#else
    std::cout << "\033[2J\033[H";
#endif
}

void pause() {
    if (!stdinIsTty()) return;
    std::cout << "\n按回车键继续...";
    std::cout.flush();
    std::string dummy;
    std::getline(std::cin, dummy);
}

void showTitle(const std::string& title) {
    const int width = 78;
    std::cout << std::string(width, '=') << "\n";
    size_t w = displayWidth(title);
    size_t left = w < static_cast<size_t>(width)
                      ? (static_cast<size_t>(width) - w) / 2
                      : 0;
    std::cout << std::string(left, ' ') << title << "\n";
    std::cout << std::string(width, '=') << "\n";
}

void showLine(char c, int width) {
    std::cout << std::string(static_cast<size_t>(width), c) << "\n";
}

void showInfo(const std::string& msg) {
    std::cout << "【提示】" << msg << "\n";
}

void showSuccess(const std::string& msg) {
    std::cout << "【成功】" << msg << "\n";
}

void showWarning(const std::string& msg) {
    std::cout << "【注意】" << msg << "\n";
}

void showError(const std::string& msg) {
    std::cout << "【错误】" << msg << "\n";
}

std::string readLine(const std::string& prompt, bool allowEmpty) {
    while (true) {
        std::cout << prompt;
        std::cout.flush();
        std::string line;
        if (!std::getline(std::cin, line)) {
            throw InputClosed();
        }
        line = trim(line);
        if (!allowEmpty && line.empty()) {
            showWarning("输入不能为空，请重新输入。");
            continue;
        }
        return line;
    }
}

std::string readPassword(const std::string& prompt) {
    std::cout << prompt;
    std::cout.flush();
#ifdef _WIN32
    if (stdinIsTty()) {
        std::string pwd;
        while (true) {
            int ch = _getch();
            if (ch == '\r' || ch == '\n') break;
            if (ch == 0 || ch == 224) {
                (void)_getch();
                continue;
            }
            if (ch == 3) {
                std::cout << "\n";
                throw InputClosed();
            }
            if (ch == 8) {
                if (!pwd.empty()) {
                    pwd.pop_back();
                    std::cout << "\b \b";
                    std::cout.flush();
                }
                continue;
            }
            pwd.push_back(static_cast<char>(ch));
            std::cout << '*';
            std::cout.flush();
        }
        std::cout << "\n";
        return pwd;
    }
#endif
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw InputClosed();
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

std::string readRequired(const std::string& prompt,
                         const std::string& fieldName, size_t maxBytes) {
    while (true) {
        std::string value = readLine(prompt, false);
        if (value.size() > maxBytes) {
            showWarning(fieldName + "长度超过限制（最多 " +
                        std::to_string(maxBytes) + " 字节），请重新输入。");
            continue;
        }
        if (containsPipe(value)) {
            showWarning(fieldName + "不能包含字符 '|'，请重新输入。");
            continue;
        }
        return value;
    }
}

int readInt(const std::string& prompt, int minValue, int maxValue) {
    while (true) {
        std::string line = readLine(prompt, false);
        int value = 0;
        if (!tryParseInt(line, value)) {
            showWarning("请输入有效的整数。");
            continue;
        }
        if (value < minValue || value > maxValue) {
            showWarning("请输入 " + std::to_string(minValue) + " 到 " +
                        std::to_string(maxValue) + " 之间的整数。");
            continue;
        }
        return value;
    }
}

double readDouble(const std::string& prompt, double minValue,
                  double maxValue) {
    while (true) {
        std::string line = readLine(prompt, false);
        double value = 0.0;
        if (!tryParseDouble(line, value)) {
            showWarning("请输入有效的数字。");
            continue;
        }
        if (value < minValue - 1e-9 || value > maxValue + 1e-9) {
            showWarning("数值必须在 " + formatDouble(minValue, 1) + " 到 " +
                        formatDouble(maxValue, 1) + " 之间。");
            continue;
        }
        return value;
    }
}

bool readYesNo(const std::string& prompt, bool defaultYes) {
    while (true) {
        std::cout << prompt << (defaultYes ? " [Y/n]: " : " [y/N]: ");
        std::cout.flush();
        std::string line;
        if (!std::getline(std::cin, line)) throw InputClosed();
        line = toLower(trim(line));
        if (line.empty()) return defaultYes;
        if (line == "y" || line == "yes" || line == "是" || line == "1") {
            return true;
        }
        if (line == "n" || line == "no" || line == "否" || line == "0") {
            return false;
        }
        showWarning("请输入 y 或 n。");
    }
}

std::string readGender(const std::string& prompt) {
    std::cout << prompt << "\n"
              << "  1. 男\n"
              << "  2. 女\n"
              << "  3. 其他\n";
    int choice = readInt("请选择 [1-3]: ", 1, 3);
    switch (choice) {
        case 1: return "男";
        case 2: return "女";
        default: return "其他";
    }
}

static uint64_t fnv1a(const std::string& data, uint64_t hash) {
    for (unsigned char c : data) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string generateSalt() {
    uint64_t value = 0;
    try {
        std::random_device rd;
        std::mt19937_64 gen((static_cast<uint64_t>(rd()) << 32) ^
                            static_cast<uint64_t>(rd()) ^
                            static_cast<uint64_t>(std::time(nullptr)));
        value = gen();
    } catch (...) {
        value = static_cast<uint64_t>(std::time(nullptr)) * 1315423911ULL;
    }
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << value;
    return oss.str();
}

std::string hashPassword(const std::string& password,
                         const std::string& salt) {
    const std::string base = salt + "|" + password;
    uint64_t hash = 1469598103934665603ULL;
    for (int i = 0; i < 20000; ++i) {
        hash = fnv1a(base, hash);
        hash ^= static_cast<uint64_t>(i) * 0x9E3779B97F4A7C15ULL;
        hash *= 1099511628211ULL;
    }
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << hash;
    return oss.str();
}

namespace {

constexpr int kPasswordV2Iterations = 20000;
constexpr const char kPasswordV2Prefix[] = "v2$";

std::string hexEncodeRaw(const std::string& raw) {
    static const char kHexDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(raw.size() * 2);
    for (unsigned char c : raw) {
        out.push_back(kHexDigits[c >> 4]);
        out.push_back(kHexDigits[c & 0x0F]);
    }
    return out;
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return diff == 0;
}

}  // namespace

std::string hashPasswordV2(const std::string& password,
                           const std::string& salt) {
    // 多轮迭代：h0 = SHA256(salt + "|" + password)；
    // h(i) = SHA256(h(i-1) 的 32 字节原始摘要 + salt + "|" + password)
    const std::string base = salt + "|" + password;
    std::string digest = crypto::sha256Raw(base);
    for (int i = 1; i < kPasswordV2Iterations; ++i) {
        digest = crypto::sha256Raw(digest + base);
    }
    return hexEncodeRaw(digest);
}

std::string makeStoredPassword(const std::string& password) {
    std::string salt = generateSalt();
    return std::string(kPasswordV2Prefix) + salt + "$" +
           hashPasswordV2(password, salt);
}

bool isLegacyPasswordHash(const std::string& stored) {
    return stored.rfind(kPasswordV2Prefix, 0) != 0;
}

bool verifyPassword(const std::string& password, const std::string& stored) {
    if (stored.rfind(kPasswordV2Prefix, 0) == 0) {
        // 新版格式：v2$<salt>$<hash>
        std::string rest = stored.substr(sizeof(kPasswordV2Prefix) - 1);
        size_t pos = rest.find('$');
        if (pos == std::string::npos || pos == 0) return false;
        std::string salt = rest.substr(0, pos);
        std::string expected = rest.substr(pos + 1);
        if (expected.empty()) return false;
        return constantTimeEquals(expected, hashPasswordV2(password, salt));
    }
    // 旧版格式：<salt>$<hash>（FNV-1a 迭代），保持向后兼容
    size_t pos = stored.find('$');
    if (pos == std::string::npos) return false;
    std::string salt = stored.substr(0, pos);
    std::string expected = stored.substr(pos + 1);
    return constantTimeEquals(expected, hashPassword(password, salt));
}

bool containsPipe(const std::string& s) {
    return s.find('|') != std::string::npos;
}

bool isValidAccount(const std::string& account) {
    if (account.size() < 3 || account.size() > 20) return false;
    for (unsigned char c : account) {
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

bool isValidPhone(const std::string& phone) {
    if (phone.empty()) return true;
    if (phone.size() < 5 || phone.size() > 20) return false;
    for (unsigned char c : phone) {
        if (!std::isdigit(c) && c != '+' && c != '-' && c != ' ') {
            return false;
        }
    }
    return true;
}

bool isValidName(const std::string& name) {
    if (name.empty() || name.size() > 60) return false;
    if (containsPipe(name)) return false;
    for (unsigned char c : name) {
        if (c == '\n' || c == '\r' || c == '\t' ||
            (c < 0x20 && c != 0x20)) {
            return false;
        }
    }
    return true;
}

bool isValidPassword(const std::string& password) {
    if (password.size() < 6 || password.size() > 32) return false;
    for (unsigned char c : password) {
        if (std::isspace(c)) return false;
    }
    return true;
}

std::string defaultPasswordFor(Role role) {
    switch (role) {
        case Role::Student: return "123456";
        case Role::Teacher: return "teacher123";
        case Role::Admin:   return "admin123";
        default:            return "123456";
    }
}

}
}
