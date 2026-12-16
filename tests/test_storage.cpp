#include <filesystem>

#include "storage.h"
#include "test_framework.h"

using namespace sgs;

namespace {

// 每个用例使用系统临时目录下的独立子目录，析构时自动清理，不污染仓库。
struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& name)
        : path(std::filesystem::temp_directory_path() / "sgs_unit_tests" /
               name) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }

    std::string file(const std::string& name) const {
        return (path / name).string();
    }
};

}  // namespace

SGS_TEST(ensure_dir_creates_nested_directories) {
    TempDir tmp("ensure_dir");
    std::string nested = tmp.file("a/b/c");
    SGS_CHECK(storage::ensureDir(nested));
    SGS_CHECK(storage::directoryExists(nested));
    SGS_CHECK(!storage::fileExists(nested));
    SGS_CHECK(storage::ensureDir(nested));  // 已存在时同样返回 true
    SGS_CHECK(storage::ensureDir(""));      // 空路径视为成功
}

SGS_TEST(write_lines_read_lines_roundtrip) {
    TempDir tmp("roundtrip");
    std::string path = tmp.file("data.txt");
    SGS_CHECK(!storage::fileExists(path));
    SGS_CHECK(storage::writeLines(path, {"第一行", "second", "", "第三行"}));
    SGS_CHECK(storage::fileExists(path));
    auto lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(4));
    SGS_CHECK_EQ(lines[0], std::string("第一行"));
    SGS_CHECK_EQ(lines[1], std::string("second"));
    SGS_CHECK_EQ(lines[2], std::string(""));
    SGS_CHECK_EQ(lines[3], std::string("第三行"));
}

SGS_TEST(read_lines_strips_crlf_and_bom) {
    TempDir tmp("crlf_bom");
    std::string path = tmp.file("bom.txt");
    // 带 UTF-8 BOM 且使用 CRLF 换行的文件（模拟 Windows 记事本保存的文本）
    storage::writeTextFile(path, "alpha\r\nbeta\r\n", true);
    auto lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(2));
    SGS_CHECK_EQ(lines[0], std::string("alpha"));
    SGS_CHECK_EQ(lines[1], std::string("beta"));
}

SGS_TEST(read_lines_missing_file_throws) {
    TempDir tmp("missing");
    SGS_CHECK_THROWS(storage::readLines(tmp.file("nope.txt")), AppException);
}

SGS_TEST(append_line_appends_content) {
    TempDir tmp("append");
    std::string path = tmp.file("log.txt");
    storage::writeLines(path, {"first"});
    storage::appendLine(path, "second");
    auto lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(2));
    SGS_CHECK_EQ(lines[0], std::string("first"));
    SGS_CHECK_EQ(lines[1], std::string("second"));
}

SGS_TEST(copy_and_remove_file) {
    TempDir tmp("copy");
    std::string src = tmp.file("src.txt");
    std::string dst = tmp.file("dst.txt");
    storage::writeLines(src, {"hello", "world"});
    SGS_CHECK(storage::copyFile(src, dst));
    SGS_CHECK_EQ(storage::readLines(dst).size(), size_t(2));
    SGS_CHECK(!storage::copyFile(tmp.file("missing.txt"), dst));
    SGS_CHECK(storage::removeFile(dst));
    SGS_CHECK(!storage::fileExists(dst));
    SGS_CHECK(storage::removeFile(dst));  // 删除不存在的文件也视为成功
    SGS_CHECK(storage::fileExists(src));
}

SGS_TEST(list_file_names_filters_by_suffix_and_sorts) {
    TempDir tmp("list");
    storage::writeLines(tmp.file("b.txt"), {"1"});
    storage::writeLines(tmp.file("A.TXT"), {"2"});
    storage::writeLines(tmp.file("c.log"), {"3"});
    storage::ensureDir(tmp.file("sub"));

    // 后缀不区分大小写，结果按文件名排序（A.TXT 在 b.txt 之前）
    auto txt = storage::listFileNames(tmp.path.string(), ".txt");
    SGS_CHECK_EQ(txt.size(), size_t(2));
    SGS_CHECK_EQ(txt[0], std::string("A.TXT"));
    SGS_CHECK_EQ(txt[1], std::string("b.txt"));

    // 不带后缀时列出全部文件，子目录不计入
    auto all = storage::listFileNames(tmp.path.string());
    SGS_CHECK_EQ(all.size(), size_t(3));

    auto subdirs = storage::listSubdirectories(tmp.path.string());
    SGS_CHECK_EQ(subdirs.size(), size_t(1));
    SGS_CHECK_EQ(subdirs[0], std::string("sub"));

    // 目录不存在时返回空列表而不是抛异常
    auto none = storage::listFileNames(tmp.file("missing_dir"));
    SGS_CHECK(none.empty());
}

SGS_TEST(write_lines_overwrite_is_atomic_and_leaves_no_temp_file) {
    TempDir tmp("atomic_write_lines");
    std::string path = tmp.file("data.txt");
    SGS_CHECK(storage::writeLines(path, {"old1", "old2"}));
    // 覆盖写入：内容完全替换为新内容
    SGS_CHECK(storage::writeLines(path, {"new1"}));
    auto lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(1));
    SGS_CHECK_EQ(lines[0], std::string("new1"));
    // 目录里不应残留 .tmp 临时文件
    auto names = storage::listFileNames(tmp.path.string());
    SGS_CHECK_EQ(names.size(), size_t(1));
    SGS_CHECK_EQ(names[0], std::string("data.txt"));
}

SGS_TEST(write_text_file_overwrite_replaces_content_and_cleans_temp) {
    TempDir tmp("atomic_write_text");
    std::string path = tmp.file("report.txt");
    storage::writeTextFile(path, "第一版内容", true);
    storage::writeTextFile(path, "第二版", false);
    auto lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(1));
    SGS_CHECK_EQ(lines[0], std::string("第二版"));
    // 带 BOM 写入后读回内容不含 BOM
    storage::writeTextFile(path, "带BOM内容", true);
    lines = storage::readLines(path);
    SGS_CHECK_EQ(lines.size(), size_t(1));
    SGS_CHECK_EQ(lines[0], std::string("带BOM内容"));
    auto names = storage::listFileNames(tmp.path.string());
    SGS_CHECK_EQ(names.size(), size_t(1));
    SGS_CHECK_EQ(names[0], std::string("report.txt"));
}

SGS_TEST(copy_file_overwrite_is_atomic_and_cleans_temp) {
    TempDir tmp("atomic_copy");
    std::string src = tmp.file("src.txt");
    std::string dst = tmp.file("dst.txt");
    storage::writeLines(src, {"source"});
    storage::writeLines(dst, {"stale", "content"});
    SGS_CHECK(storage::copyFile(src, dst));
    auto lines = storage::readLines(dst);
    SGS_CHECK_EQ(lines.size(), size_t(1));
    SGS_CHECK_EQ(lines[0], std::string("source"));
    // 源文件不存在：返回失败，且目标文件保持原内容不变
    SGS_CHECK(!storage::copyFile(tmp.file("missing.txt"), dst));
    lines = storage::readLines(dst);
    SGS_CHECK_EQ(lines.size(), size_t(1));
    SGS_CHECK_EQ(lines[0], std::string("source"));
    // 目录中只有两个目标文件，不残留 .tmp
    auto names = storage::listFileNames(tmp.path.string());
    SGS_CHECK_EQ(names.size(), size_t(2));
}

SGS_TEST(write_lines_to_missing_directory_fails_cleanly) {
    TempDir tmp("atomic_write_missing_dir");
    std::string path = tmp.file("no_such_dir/data.txt");
    SGS_CHECK(!storage::writeLines(path, {"x"}));
    SGS_CHECK(!storage::fileExists(path));
    auto names = storage::listFileNames(tmp.path.string());
    SGS_CHECK(names.empty());
}
