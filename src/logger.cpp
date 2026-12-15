#include "logger.h"

#include "storage.h"
#include "utils.h"

namespace sgs {

static std::string sanitizeField(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c == '|' || c == '\n' || c == '\r' || c == '\t') {
            c = ' ';
        }
    }
    return out;
}

std::string LogEntry::toRecord() const {
    return sanitizeField(time) + "|" + sanitizeField(account) + "|" +
           roleToken(role) + "|" + sanitizeField(action) + "|" +
           sanitizeField(detail);
}

bool LogEntry::fromRecord(const std::string& record, LogEntry& out) {
    std::vector<std::string> fields = util::split(record, '|');
    if (fields.size() != 5) return false;
    out.time = fields[0];
    out.account = fields[1];
    out.role = roleFromToken(fields[2]);
    out.action = fields[3];
    out.detail = fields[4];
    return true;
}

void OperationLog::setPath(const std::string& path) {
    path_ = path;
}

void OperationLog::load() {
    entries_.clear();
    if (!storage::fileExists(path_)) return;
    std::vector<std::string> lines = storage::readLines(path_);
    for (const auto& line : lines) {
        if (util::trim(line).empty()) continue;
        LogEntry entry;
        if (LogEntry::fromRecord(line, entry)) {
            entries_.push_back(std::move(entry));
        }
    }
}

void OperationLog::append(const std::string& account, Role role,
                          const std::string& action,
                          const std::string& detail) {
    LogEntry entry;
    entry.time = util::nowTimestamp();
    entry.account = account;
    entry.role = role;
    entry.action = action;
    entry.detail = detail;
    entries_.push_back(entry);

    try {
        storage::appendLine(path_, entry.toRecord());
    } catch (...) {
    }
}

std::vector<LogEntry> OperationLog::search(const std::string& keyword,
                                           const std::string& account,
                                           const std::string& date) const {
    std::string kw = util::toLower(util::trim(keyword));
    std::string acc = util::trim(account);
    std::string day = util::trim(date);

    std::vector<LogEntry> result;
    for (const auto& entry : entries_) {
        if (!acc.empty() && entry.account.find(acc) == std::string::npos) {
            continue;
        }
        if (!day.empty() && entry.time.compare(0, day.size(), day) != 0) {
            continue;
        }
        if (!kw.empty()) {
            std::string haystack = util::toLower(
                entry.account + " " + entry.roleText() + " " +
                entry.action + " " + entry.detail);
            if (haystack.find(kw) == std::string::npos) {
                continue;
            }
        }
        result.push_back(entry);
    }
    return result;
}

void OperationLog::renameAccount(const std::string& from,
                                 const std::string& to) {
    bool changed = false;
    for (auto& entry : entries_) {
        if (entry.account == from) {
            entry.account = to;
            changed = true;
        }
    }
    if (changed) save();
}

void OperationLog::clear() {
    entries_.clear();
    storage::writeLines(path_, {});
}

void OperationLog::save() const {
    std::vector<std::string> lines;
    lines.reserve(entries_.size());
    for (const auto& entry : entries_) {
        lines.push_back(entry.toRecord());
    }
    storage::writeLines(path_, lines);
}

}
