#pragma once

#include "common.h"

namespace sgs {

struct LogEntry {
    std::string time;
    std::string account;
    Role role = Role::Unknown;
    std::string action;
    std::string detail;

    std::string roleText() const { return roleName(role); }
    std::string toRecord() const;
    static bool fromRecord(const std::string& record, LogEntry& out);
};

class OperationLog {
public:
    void setPath(const std::string& path);
    void load();
    void append(const std::string& account, Role role,
                const std::string& action, const std::string& detail);
    const std::vector<LogEntry>& entries() const { return entries_; }
    std::vector<LogEntry> search(const std::string& keyword,
                                 const std::string& account,
                                 const std::string& date) const;
    // 把某个账号名下的历史日志改挂到新账号（学号变更时级联使用）
    void renameAccount(const std::string& from, const std::string& to);
    void clear();
    void save() const;

private:
    std::vector<LogEntry> entries_;
    std::string path_;
};

}
