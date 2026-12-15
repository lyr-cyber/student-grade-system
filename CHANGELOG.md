# 更新日志

本项目遵循 [语义化版本](https://semver.org/lang/zh-CN/)，格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)。

## [未发布]

后续迭代计划：自动化测试、持续集成、导入解析增强、界面模块拆分、密码哈希升级、学号修改、CSV 导出等。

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

[v1.0.0]: https://github.com/lyr-cyber/student-grade-system/releases/tag/v1.0.0
