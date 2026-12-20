[English](README.md) · **简体中文** · [Français](README.fr.md)

# Codex Naturalis

`LO02` · `C++17` · `CMake 3.20+` · `v3.5.1`

LO02 课程策略卡牌游戏。可以单人挑战 Tybor，也可以由 2–4 名真人或 AI 在同一台电脑上对局。控制台使用英文。

[下载 v3.5.1](https://github.com/sryhorizon222gh/Codex-Naturalis-LO02/releases/tag/v3.5.1) · [算法说明](ALGORITHMS.md) · [开发记录](progress.md)

## 快速开始

需要 C++17 编译器和 CMake 3.20 及以上版本。Ninja 可选。在项目根目录执行以下命令。

```sh
cmake -S . -B build
cmake --build build --config Release
./build/codex_naturalis --style ascii --seed 1 --no-save
```

Windows 下运行 `build\codex_naturalis.exe`，使用 Visual Studio 生成器时运行 `build\Release\codex_naturalis.exe`。启用 `--no-save` 后，存档和成就仅保留到本次退出。

> **第一次玩？** 输入 `howto` 看玩法，输入 `help` 查命令，在主菜单输入 `rules` 查看设置。

### 第一回合 · 种子 1

1. 输入 `easy`，再输入名字 `A`。按回车接受默认棋子颜色。
2. 输入 `b` 选择起始牌背面，再输入 `1` 选择秘密目标。
3. 输入 `hint`。第一条建议能得 1 分，5.2 是用于排序的评估值。
4. 输入 `l 74 f`，正面还缺两个昆虫符号。输入 `l 74 b` 查看背面的四个合法位置。
5. 位置 2 显示 `-1 Fungi +1 Insect`。输入 `p #2` 盖住一个真菌符号，并获得一个永久昆虫符号。
6. 输入 `3` 补牌。观察 Tybor 从两列各拿一张牌，再输入 `progress` 查看进度。

## 玩法说明

- **开局**　先选起始牌的朝向，再看手牌。正面有永久中心符号，背面有四个王国角。最后从两个秘密目标中选一个。
- **回合**　斜向放一张牌，至少盖住一个角，再按提示补牌。所有被盖的角都必须是空角（`.`）或带符号的可见角，不能盖 `x`。被盖的符号失效。资源卡和金卡背面没有门槛，提供四个空角和一个永久资源。
- **金卡**　放置前检查 `needs`，不消耗资源。放置后只计一次分。`[X]` 仅表示牌色。`2C` 每盖一角得 2 分，`1Q/K/M` 每个可见的对应物件得 1 分。Forest Chronicles 的 `1S/2S/3S` 按每套完整组合给出标示分数。
- **终局**　即时分达到门槛（默认 20 分）或两个暗堆都抽空时，完成本轮，再玩一整轮。即时分加两个公共目标和一个秘密目标的得分，总分最高者获胜。多人同分时比较目标分，仍相同则共同获胜。
- **Tybor**　依次检查 A、B 两列，每列最多取一张。满足金卡门槛时只得印刷分。否则优先把 5 分或匹配公共目标的金卡当资源，再选资源卡，最后才取剩余金卡。他没有棋盘和目标分，平局时获胜。

## 操作命令

输入 `1` 或 `tybor` 选择难度，也可以直接输入 `easy`、`standard` 或 `hard`。多人局输入人数（2–4），再依次选择姓名和颜色。输入 `ai random|greedy|heuristic [name]` 添加 AI。姓名可以是 `q`，用 `/cancel` 或 `/quit` 返回菜单。

`rules target N` · `rules final-draw on|off` · `rules expansion standard|chronicles`

菜单设置对新局生效。目标分须为正整数。存档保留原规则和撤销权限。

| 输入 | 操作 |
| --- | --- |
| `howto` / `help` / `?` | 玩法或命令表。 |
| `l ID f` / `l ID b` | 按牌号预览正面或背面的合法落点、即时分和可见符号净变化（小写 L）。 |
| `p #1` / `p 1` | 选择本回合最近一次预览的第一个位置。 |
| `p ID f X Y` | 直接放置。背面用 `b`。X 向右递增，Y 向下递增。 |
| `1–6` / `rest` | 补牌时选择来源，无法合法放牌时可休息。 |
| `boards` / `hand` / `goals` / `progress` | 查看公共棋盘、手牌或目标图示与预计总分。补牌时也可用。 |
| `hint` | 推荐起始牌面、目标，或最多三个放置或补牌选项。 |
| `undo` / `redo` | 撤销或重做一次决策及后续自动响应。 |
| `save [name]` / `load [name]` / `saves` / `delete <name>` | 保存、读取、列出或删除。默认槽位为 `quicksave`。 |
| `replay [name]` | 回放存档或当前对局，终局后也可用。用 `n`、`p`、`g N`、`log` 浏览，`q` 退出。 |
| `ach` / `achievements` | 查看 37 项成就，隐藏成就解锁后显示。 |
| `show` / `redraw` | 刷新当前回合，补牌时也可用。 |
| `style color` / `style unicode` / `style ascii` | 切换显示方式。 |
| `menu` / `q` / `quit` | 返回菜单或退出。 |

<details>
<summary>启动参数与文件位置</summary>

- `--help` / `-h` 查看参数，顺序不限。`--seed` 范围为 0–4294967295，每局递增。
- `--target-score N`、`--no-final-draw`、`--expansion standard|chronicles` 设置初始规则。
- `--style color|unicode|ascii` 覆盖自动检测。默认情况下，`TERM=dumb` 使用 ASCII，非空 `NO_COLOR` 使用无色 Unicode，支持颜色的交互终端使用彩色。
- `--benchmark N` 让 Heuristic、Greedy 和 Random 轮换座位进行 N 局测试。建议指定种子且 N 为 3 的倍数。每组三次轮换共用一个种子。
- `--profile PATH` 指定真人共享档案。`--no-save` 优先。`--saves-dir DIR` 可替换默认的 `saves` 目录，该目录与 `achievements.txt` 位于同一位置。
  - Windows · `%APPDATA%\CodexNaturalis`
  - macOS · `~/Library/Application Support/CodexNaturalis`
  - Linux · `$XDG_DATA_HOME/codex-naturalis` / `~/.local/share/codex-naturalis`

</details>

## LO02 · 项目架构

- **核心** · `src/core/` 中的 `GameBuilder` 负责构建对局，`GameStateValidator` 校验牌数、阶段、覆盖顺序、连通性与结果。`Game` 控制回合，`Board` 提供预览和只读迭代。牌库通过 `std::unique_ptr` 持有多态卡牌。内置基础牌包含 40 张资源卡、40 张金卡、6 张起始牌和 16 张目标卡。
- **AI** · `src/ai/` 的 `PlayerController` 策略 RandomAI、GreedyAI 和 HeuristicAI 通过受限的 `PlayerView` 读取公开市场快照，返回内置命令。`MoveAnalyzer` 根据市场需求、永久资源和合法位置评估选择。最后一次放牌优化实际得分，单人末轮补牌依据公开信息估算 Tybor 分数区间。
- **历史** · `src/session/` 在 v2 存档中记录命令和游标，检查牌库版本与 64 位 FNV-1a 指纹，通过 `SessionObserver` 同步。单人撤销包含 Tybor 的响应，多人撤销需开局前全员同意。非法操作保留重做记录。AI 中间停点仅在本次会话有效，读档会继续已记录的动作。
- **控制台** · `src/console/` 读取 `GameEvent` 重建棋盘并解释 Tybor 的行动。交接时先确认下一位真人玩家再查看私人信息。回放展示公开动作和棋盘。终端历史及存档可能包含私人信息。
- **成就** · `src/achievements/` 轮询 `Game::events()`。工厂方法创建目录，模板方法结合策略与组合规则，备忘录将档案快照与存储分离。只有真人累计成就，所有座位参与排名。
- **扩展** · `src/expansions/` 通过 `ExpansionRegistry` 串联工厂装饰器。Forest Chronicles 增加组合奖励和菱形目标。Ludikbazar 可自定义 `CardFactory` 和 `ObjectiveFactory`。精灵卡可用 `BonusStrategy` 实现计分，改变回合顺序还需调整 `Game` 的状态转换。用 `RivalStrategy` 注入单人对手，通过固定 `DeckOrder` 测试。

## 测试与课程导出

```sh
ctest --test-dir build -C Release --output-on-failure
cmake -S . -B build -DCODEX_EXTENDED_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

启用 `BUILD_TESTING` 后，`codex_tests` 默认运行全部 14 组测试，也可传入组名。扩展测试包含 1000 局对局。

Intel macOS 的 AppleClang 16 在链接时可能破坏 UBSan 函数类型标记。请在独立 Debug 构建中使用完整 LTO，保留间接调用检查。

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-flto -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build build-san
ctest --test-dir build-san --output-on-failure
```

### Projet.zip

```sh
python3 tools/export_course_zip.py --dry-run
python3 tools/export_course_zip.py
python3 tools/export_course_zip.py --output /tmp/codex-course
```

第一条命令检查文件。后两条导出命令任选其一，将源码和三份 README 复制到新建或空目录（默认 `Projet/Codex-Naturalis-V3.5.1`）。ZIP 需另行打包。

---

Qt 界面、局域网代码和素材归档于标签 `v2.0`。
