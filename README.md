# Codex Naturalis · LO02

**2026 年 12 月 20 日｜v3.5.1 源码已导出，25 页论文审阅稿已完成，课程作业尚未提交。**

[阅读论文审阅稿](report/LO02-Codex-Naturalis-v3.5.1-review.pdf) · [查看七张 UML](report/UML-review-v2.pdf) · [运行游戏](Codex-Naturalis-LO02-src/README.zh-CN.md) · [教师答疑与提交说明](LO02/Projet-2026.md)

## 当前进度

| 工作项 | 进度与证据 |
|---|---|
| 游戏 | C++17 控制台版本支持单人挑战 Tybor、2–4 人同机对局、自动席位、存档、回放、成就与 Forest Chronicles。局域网多人方案仍是草案，未纳入本版。 |
| 交付源码 | [Projet/Codex-Naturalis-V3.5.1](Projet/Codex-Naturalis-V3.5.1/) 已导出，对应开发仓库标签 v3.5.1 和提交 `800270e`。请在开发目录或临时目录构建。 |
| 独立复测 | Intel macOS、Apple Clang 16、CMake 4.5.1、Release 扩展配置下，[14 组](report/data/ctest.txt)共 [134 项测试](report/data/cases.txt)通过，含 1,000 局逐步校验。另有[种子 1 操作实录](report/data/demo.txt)与 [300 局策略比较](report/data/bench.txt)。 |
| 论文 | [LaTeX 工程](report/)已整合确认过的第二版 UML，完成中英文摘要、七章正文、结论和参考文献。黑白 PDF 共 25 页，已逐页检查，待团队审阅。 |
| 视频与提交 | 演示视频链接、时间码和个人信息仍留空。Projet 目前只有源码，尚未放入最终报告或生成提交包。 |

## 恢复工作时

1. 在本地填写 [team_config.tex](report/team_config.tex) 的封面信息、实际分工、任务估时、个人工时及贡献比例。按实际人数调整表格，核实贡献合计为 100%。公开分支保留占位，不上传学号等个人信息。
2. 完成带解说的演示视频，最长 10 分钟、最大 99 MB。嵌入 PDF 或提供可访问的 B 站链接，核对时间码。
3. 复核第 6、7 章的计划与实际完成情况，清理审阅标记。按[编译说明](report/README.md)重新生成 `report/build/main.pdf`。当前审阅稿已达 25 页上限，填入资料后重新检查 20–25 页要求、目录、图表和链接。
4. 按[项目书](LO02/LO02_Projet_A26_subjet.pdf)第 5 节核验交付物。将定稿 PDF 放入 `Projet/`，与唯一一份未压缩源码目录并列。只压缩该文件夹为 `Projet.zip`，解压后应只有一个 `Projet/` 顶层目录。排除构建产物、可执行文件、目标文件、系统缓存及旧版本。
5. 由一名组员在 **2026 年 12 月 28 日 23:59 前**提交超星，上传后检查网页显示。

## 工作区与版本管理

本工作区快照保留以下目录。GitHub 的 `main` 用于开发，`lo02-workspace-v3.5.1` 用于留存完整工作区。快照中的开发目录按普通文件保存，不含嵌套 Git 元数据、IDE 配置及本机构建缓存。

| 目录 | 用途 |
|---|---|
| [Codex-Naturalis-LO02-src](Codex-Naturalis-LO02-src/) | 开发源码、测试、工具、[算法说明](Codex-Naturalis-LO02-src/ALGORITHMS.md)与[版本记录](Codex-Naturalis-LO02-src/progress.md) |
| [LO02](LO02/) | 项目书、教师答疑、课程讲义与英文规则书 |
| [report](report/) | 论文、图源、复测记录及[论文源码压缩包](report/LO02-LaTeX-source.zip) |
| [Projet](Projet/) | 课程交付暂存目录 |
| [archives](archives/) | releases 存放历史源码压缩包，exports 存放旧交付目录 |
| [references](references/) | 外部 Java 演示项目，仅供参考，不纳入课程提交包 |

换版时先将旧交付源码移入 `archives/exports/`，保留报告。导出脚本默认输出到开发目录内部，需从工作区根目录显式指定平级路径。下例仅用于重新导出 v3.5.1，目标目录非空时会拒绝覆盖。

```sh
python3 Codex-Naturalis-LO02-src/tools/export_course_zip.py --output Projet/Codex-Naturalis-V3.5.1
```
