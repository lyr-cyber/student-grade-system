# 更新日志

本项目遵循 [语义化版本](https://semver.org/lang/zh-CN/)，格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)。

## [未发布]

后续迭代计划：导入解析增强、界面模块拆分、密码哈希升级、学号修改、CSV 导出等。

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

[v1.2.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.2.0
[v1.1.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.1.0
[v1.0.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.0.0
