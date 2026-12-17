# 更新日志

本项目遵循 [语义化版本](https://semver.org/lang/zh-CN/)，格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)。

## [v1.13.0] - 2026-12-16

### 新增

- 支持修改教师工号（登录账号）：`GradeSystem::changeTeacherNo` 级联迁移该教师的登录记录与操作日志，原工号立即失效；管理班级按班级名关联，保持不变
- 管理员「账号管理」菜单新增「修改教师工号（级联更新登录记录/日志）」入口
- 工号变更做格式、唯一性与权限校验，校验失败不改动任何数据；操作日志记录变更明细
- 新增 4 组单元测试：登录记录/日志迁移、重启后持久化、输入校验、权限控制（学生/教师无权操作）

### 变更

- README 权限说明、功能列表、测试规模与版本演进表同步更新

## [v1.12.0] - 2026-12-16

### 安全 / 可靠性

- 数据文件写入改为「临时文件 + 原子替换」：`writeLines` / `writeTextFile` 先写同目录 `.tmp` 临时文件，成功后原子改名覆盖目标文件；写入中途失败不会把原数据文件截断成半截
- 文件复制（备份/恢复使用）改为原子覆盖：复制失败时目标文件保持原内容不变，不再出现只写了一半的数据文件
- 新增 4 组存储层测试：覆盖写、BOM 文本覆盖、复制失败保留原文件、无残留 `.tmp` 临时文件、目标目录不存在时干净失败

### 变更

- README 数据安全说明补充原子写入机制，测试规模与版本演进表同步更新

## [v1.11.0] - 2026-12-15

### 重构

- 将 1800 余行的 `GradeSystem.cpp` 按职责拆分为 6 个实现文件：核心生命周期与持久化（`GradeSystem.cpp`）、认证与权限（`GradeSystemAuth.cpp`）、查询与统计数据集（`GradeSystemQueries.cpp`）、学生/教师账号管理（`GradeSystemStudents.cpp`）、成绩与科目管理及批量导入（`GradeSystemGrades.cpp`）、备份与恢复（`GradeSystemBackup.cpp`）
- 抽出业务层共用辅助函数到 `GradeSystemInternal.h`（inline 实现），消除拆分后的重复代码
- 纯行为保持重构：拆分过程零逻辑改动，82 个用例 / 544 条断言全部通过，三种角色登录与菜单验证正常

### 变更

- README 目录结构更新为拆分后的实际布局，版本演进表补充本版本

## [v1.10.0] - 2026-12-15

### 新增

- 班级统计新增统计指标：各科**中位数**、**标准差**（总体标准差，衡量成绩离散程度）、**优秀人数与优秀率**（≥90 分占比），以及全班整体优秀条数与优秀率
- 控制台「班级学业统计」、TXT 统计报表、HTML 可视化报告（整体优秀率卡片 + 科目统计表新增中位数/标准差/优秀率列）同步展示新指标
- `common.h` 新增 `kExcellentScore = 90.0` 常量
- 新增中位数/标准差/优秀率单元测试：偶数样本、单成绩（标准差为 0）、无成绩场景

### 变更

- `SubjectStat` 增加 `median` / `stdDev` / `excellentCount` / `excellentRate`，`ClassStatistics` 增加 `overallExcellent` / `overallExcellentRate`
- README 功能列表、统计规则与版本演进表同步更新

## [v1.9.0] - 2026-12-15

### 性能优化

- 账号批量导入改为「整批校验 + 一次性落盘」：新增 `GradeSystem::addStudentsBatch` / `addTeachersBatch`，批量导入 N 个账号时 `users.txt` 的写入次数从 N 次降为 1 次（磁盘写入量由 O(N²) 降为 O(N)）
- 抽出 `prepareStudent` / `prepareTeacher` 统一单条新增与批量导入的校验逻辑，消除重复代码，错误提示与原行为保持一致
- 批量导入界面改用新接口：失败行仍按文件行号排序逐条报告，逐条操作日志与汇总日志保留
- 新增批量导入单元测试：合法/非法混合、批内重复、权限控制、重启后持久化并登录、50 条大批量导入

### 变更

- `models.h` 新增 `StudentRegistration` / `TeacherRegistration` 输入结构
- README 批量导入说明补充落盘行为

## [v1.8.0] - 2026-12-15

### 文档

- README 目录结构更新为模块化后的实际文件布局（`parse`、`sha256`、ConsoleUI 拆分、`tests/`、CI 工作流）
- 新增「自动化测试」使用说明（`make test` / `ctest`、74 个用例 / 482 条断言）与「版本演进」总览表
- 手动编译命令补齐全部源文件；导出文件说明补充 CSV；测试建议同步更新
- CHANGELOG 汇总 v1.0.0 – v1.8.0 全部版本记录

## [v1.7.0] - 2026-12-15

### 新增

- 班级成绩 CSV 导出 `report::exportClassGradesCsv`：矩阵格式（`学号,姓名,各科成绩`），带 UTF-8 BOM（Excel 直接打开不乱码），空成绩导出为空单元格
- `parse::joinRow`：CSV 字段编码（含分隔符类字符、引号或首尾空白的字段自动加引号，`"` 转义为 `""`），与 `splitRow` 构成可逆往返
- 教师「导出班级数据」菜单与管理员「班级统计与可视化」菜单新增「导出班级成绩 CSV」入口
- 新增 CSV 导出格式、导出后再导入一致性、特殊字段转义测试

### 变更

- README 导出文件说明补充 CSV 导出与再导入用法

## [v1.6.0] - 2026-12-15

### 新增

- 支持修改学生学号（登录账号）：`GradeSystem::changeStudentNo` 级联迁移该学生的成绩、登录记录与操作日志，原学号立即失效
- 管理员「账号管理」菜单新增「修改学生学号（级联更新成绩/登录记录/日志）」入口
- 学号变更做格式、唯一性与权限校验，校验失败不改动任何数据；操作日志记录变更明细
- 新增学号修改单元测试：迁移正确性、重启后持久化、输入校验、权限控制

### 变更

- `User` 增加 `setAccount`（仅供业务层级联修改学号使用），`OperationLog` 增加 `renameAccount`
- README 权限说明与「已知限制」同步更新（移除「学号不可修改」）

## [v1.5.0] - 2026-12-15

### 新增

- 自实现 SHA-256 算法模块 `src/sha256.*`（零第三方依赖，附 FIPS 180-4 标准测试向量）
- 新版密码哈希：随机盐 + 20,000 轮迭代 SHA-256，存储格式 `v2$salt$hash`，校验采用常量时间比较
- 兼容旧版 FNV-1a 哈希（`salt$hash`）：旧数据仍可正常登录，登录成功后自动透明升级为新格式并写入操作日志
- 新增 SHA-256、新版哈希与旧版哈希自动升级的单元测试（含基于 `GradeSystem` 的端到端升级测试）

### 变更

- `makeStoredPassword` 生成的密码哈希改为新版格式
- README 密码安全说明与「已知限制」同步更新

## [v1.4.0] - 2026-12-15

### 重构

- 将 2100 余行的 `ConsoleUI.cpp` 按职责拆分为 4 个实现文件：核心与公共查询（`ConsoleUI.cpp`）、学生菜单（`ConsoleUIStudent.cpp`）、教师菜单（`ConsoleUITeacher.cpp`）、管理员菜单（`ConsoleUIAdmin.cpp`）
- 抽出界面层共用的辅助函数到头文件 `ConsoleUIHelpers.h`（inline 实现），避免拆分后的重复实现
- 行为与界面输出保持不变，三种角色菜单逐一验证通过，全部单元测试通过

## [v1.3.0] - 2026-12-15

### 新增

- 独立导入行解析模块 `src/parse.*`，统一成绩导入与学生/教师账号批量导入的解析逻辑，消除两处重复代码
- 导入字段支持英文双引号包裹：引号内可包含分隔符，`""` 表示字面引号；自动分隔符检测会忽略引号内的分隔符
- 新增解析单元测试与基于 `GradeSystem` 的导入端到端测试

### 变更

- README、界面提示与示例导入文件同步说明引号字段用法
- 「已知限制」更新：引号/转义字段已支持，仅剩不支持字段内换行

## [v1.2.0] - 2026-12-15

### 新增

- GitHub Actions 持续集成（`.github/workflows/ci.yml`）：每次推送 / PR 自动在 Ubuntu 上用 CMake 编译并运行全部单元测试
- README 顶部显示 CI 构建状态徽章

## [v1.1.0] - 2026-12-15

### 新增

- 零依赖极简单元测试框架（`tests/test_framework.h`），用例自动注册、断言失败定位到文件与行号
- 42 个单元测试用例（293 条断言），覆盖 `utils`（字符串/宽度/校验/密码哈希）、`statistics`（绩点/排名/统计/分布）、`storage`（文件读写/列表/复制删除）
- `make test` 一键编译并运行全部测试
- CMake 集成 `ctest`：`cmake -S . -B build && cmake --build build && ctest --test-dir build`

## [v1.0.0] - 2026-12-15

### 新增

- 三种角色登录与权限控制：学生（只读）、教师（管理所带班级）、超级管理员
- 学生 / 教师 / 科目 / 成绩的增删改查
- 班级排名（并列排名规则 1,1,3）、学分加权 GPA、班级统计与分数段分布
- 批量成绩导入（明细格式 + 矩阵格式），错误行汇总提示
- TXT 文本报表与 HTML/SVG 可视化报告导出
- 操作日志审计（登录记录、关键操作留痕）
- 数据备份与恢复
- 密码加盐哈希存储
- 多方式构建：`build.bat`、CMake、Makefile

[v1.13.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.13.0
[v1.12.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.12.0
[v1.11.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.11.0
[v1.10.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.10.0
[v1.9.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.9.0
[v1.8.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.8.0
[v1.7.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.7.0
[v1.6.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.6.0
[v1.5.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.5.0
[v1.4.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.4.0
[v1.3.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.3.0
[v1.2.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.2.0
[v1.1.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.1.0
[v1.0.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.0.0
