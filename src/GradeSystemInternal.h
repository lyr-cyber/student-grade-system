#pragma once

// GradeSystem 各实现文件共用的小工具（业务层内部使用，不属于对外接口）。
// 以 inline 定义放在头文件中，避免拆分后的多个 .cpp 各自重复实现。

#include "common.h"

namespace sgs {
namespace detail {

inline std::string describeClass(const std::string& className) {
    return className.empty() ? "（未分配）" : className;
}

}
}
