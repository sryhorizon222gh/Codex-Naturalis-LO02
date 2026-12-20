# Codex Naturalis · LO02

**2026 年 12 月 20 日｜v3.5.1 源码已导出，25 页论文审阅稿已完成，自动演示已通过预检，视频待录制，课程作业尚未提交。**

[阅读论文审阅稿](report/LO02-Codex-Naturalis-v3.5.1-review.pdf) · [查看七张 UML](report/UML-review-v2.pdf) · [运行游戏](Codex-Naturalis-LO02-src/README.zh-CN.md) · [教师答疑与提交说明](LO02/Projet-2026.md)

## 当前进度

| 工作项 | 进度与证据 |
|---|---|
| 游戏 | C++17 控制台版本支持单人挑战 Tybor、2–4 人同机对局、自动席位、存档、回放、成就与 Forest Chronicles。局域网多人方案仍是草案，未纳入本版。 |
| 交付源码 | [Projet/Codex-Naturalis-V3.5.1](Projet/Codex-Naturalis-V3.5.1/) 已导出，对应开发仓库标签 v3.5.1 和提交 `800270e`。请在开发目录或临时目录构建。 |
| 独立复测 | Intel macOS、Apple Clang 16、CMake 4.5.1、Release 扩展配置下，[14 组](report/data/ctest.txt)共 [134 项测试](report/data/cases.txt)通过，含 1,000 局逐步校验。另有[种子 1 操作实录](report/data/demo.txt)与 [300 局策略比较](report/data/bench.txt)。 |
| 论文 | [LaTeX 工程](report/)已整合确认过的第二版 UML，完成中英文摘要、七章正文、结论和参考文献。黑白 PDF 共 25 页，已逐页检查，待团队审阅。 |
| 演示准备 | [中文解说稿](video/中文演示脚本.md)与[自动演示](video/自动演示说明.md)已完成。四场共 82 步输入通过 v3.5.1 实机预检，已加速走完全程并验证暂停、恢复、提前退出与结算画面保留。 |
| 视频与提交 | 演示视频链接、时间码和个人信息仍留空。Projet 目前只有源码，尚未放入最终报告或生成提交包。 |

## 录制演示视频

在 macOS 上从项目根目录运行以下命令。首次启动需要 CMake、C++17 编译器和 Python 3，构建产物只写入 `video/build/`。

```sh
cd video
./开始演示.command --check
./开始演示.command --speed 10
./开始演示.command
```

最后一条命令用于正式录制。预检通过后先开始录屏，再按回车。倒计时 3 秒后开始计时，空格暂停或继续，Q 退出。脚本使用固定种子 1 驱动真实程序，自动输入命令并在关键结果处停顿。录屏和配音需另行完成。

| 计划时间 | 画面 |
|---|---|
| 00:00–05:15 | 单人挑战 Tybor，展示规则校验、撤销、存档、回放与结算 |
| 05:15–06:50 | 双人同机，展示姓名校验、撤销权限和秘密目标交接 |
| 06:50–07:25 | 三人 Forest Chronicles 扩展局 |
| 07:25–08:40 | 四人标准局，展示终局触发与目标计分反超 |

可用 `./开始演示.command --scene 4` 单独补录第四场。全片计划 8 分 40 秒，原速配音同步尚待验收，论文时间码以最终成片为准。

## 恢复工作时

1. 在本地填写 [team_config.tex](report/team_config.tex) 的封面信息、实际分工、任务估时、个人工时及贡献比例。按实际人数调整表格，核实贡献合计为 100%。公开分支保留占位，不上传学号等个人信息。
2. 完成带解说的演示视频，最长 10 分钟、最大 99 MB。嵌入 PDF 或提供可访问的 B 站链接，核对时间码。
3. 复核第 6、7 章的计划与实际完成情况，清理审阅标记。按[编译说明](report/README.md)重新生成 `report/build/main.pdf`。当前审阅稿已达 25 页上限，填入资料后重新检查 20–25 页要求、目录、图表和链接。
4. 按[项目书](LO02/LO02_Projet_A26_subjet.pdf)第 5 节核验交付物。将定稿 PDF 放入 `Projet/`，与唯一一份未压缩源码目录并列。只压缩该文件夹为 `Projet.zip`，解压后应只有一个 `Projet/` 顶层目录。排除构建产物、可执行文件、目标文件、系统缓存及旧版本。
5. 由一名组员在 **2026 年 12 月 28 日 23:59 前**提交超星，上传后检查网页显示。

## 工作区与版本管理

本工作区快照保留以下目录。GitHub 的 `main` 用于开发，`lo02-workspace-v3.5.1` 保留论文审阅阶段的快照，`lo02-video-v3.5.1` 在此基础上加入演示资料。快照中的开发目录按普通文件保存，不含嵌套 Git 元数据、IDE 配置及本机构建缓存。

| 目录 | 用途 |
|---|---|
| [Codex-Naturalis-LO02-src](Codex-Naturalis-LO02-src/) | 开发源码、测试、工具、[算法说明](Codex-Naturalis-LO02-src/ALGORITHMS.md)与[版本记录](Codex-Naturalis-LO02-src/progress.md) |
| [LO02](LO02/) | 项目书、教师答疑、课程讲义与英文规则书 |
| [report](report/) | 论文、图源、复测记录及[论文源码压缩包](report/LO02-LaTeX-source.zip) |
| [video](video/) | 解说稿、自动演示脚本、输入序列、排练工具及[含源码的演示工具包](video/LO02-auto-demo.zip) |
| [Projet](Projet/) | 课程交付暂存目录 |
| [archives](archives/) | releases 存放历史源码压缩包，exports 存放旧交付目录 |
| [references](references/) | 外部 Java 演示项目，仅供参考，不纳入课程提交包 |

换版时先将旧交付源码移入 `archives/exports/`，保留报告。导出脚本默认输出到开发目录内部，需从工作区根目录显式指定平级路径。下例仅用于重新导出 v3.5.1，目标目录非空时会拒绝覆盖。

```sh
python3 Codex-Naturalis-LO02-src/tools/export_course_zip.py --output Projet/Codex-Naturalis-V3.5.1
```
