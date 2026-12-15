#include "ConsoleUI.h"
#include "GradeSystem.h"
#include "utils.h"

#include <iostream>

namespace {

void printUsage() {
    std::cout
        << "学生成绩管理系统（C++ 面向对象课程实践）\n"
        << "用法：StudentGradeSystem [--data-dir <目录>]\n"
        << "  --data-dir <目录>   指定数据根目录（默认当前目录）\n"
        << "  -h, --help          显示本帮助\n\n"
        << "首次运行会在数据目录下自动创建演示数据，默认账号见 README.md。\n";
}

}

int main(int argc, char** argv) {
    sgs::util::configureConsole();

    std::string baseDir = ".";
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage();
            return 0;
        }
        if (arg == "--data-dir") {
            if (i + 1 >= argc) {
                std::cout << "错误：--data-dir 需要一个目录参数。\n";
                printUsage();
                return 2;
            }
            baseDir = argv[++i];
            continue;
        }
        std::cout << "错误：未知参数 " << arg << "\n";
        printUsage();
        return 2;
    }

    sgs::GradeSystem system(baseDir);
    bool initialized = false;
    int exitCode = 0;

    try {
        system.initialize();
        initialized = true;
        sgs::ConsoleUI ui(system);
        ui.run();
    } catch (const sgs::InputClosed&) {
    } catch (const sgs::AppException& e) {
        sgs::util::showError(e.what());
        sgs::util::pause();
        exitCode = 1;
    } catch (const std::exception& e) {
        sgs::util::showError(std::string("系统发生未处理异常：") + e.what());
        sgs::util::pause();
        exitCode = 1;
    }

    if (initialized) {
        try {
            system.shutdown();
        } catch (const std::exception& e) {
            sgs::util::showError(std::string("保存数据失败：") + e.what());
            exitCode = 1;
        }
    }
    return exitCode;
}
