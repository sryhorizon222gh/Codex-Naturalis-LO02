# Codex Naturalis V2.0 · 官方美术、动效、2D 终端与多房间联机整合版 · 2026-12-16

以 `V1.2-beta.2` 零依赖 C++17 规则核心 + Qt 6 Widgets 为底座，在独立目录 `Codex-Naturalis-2026-V2.0` 中完整融合官方原版美术、桌游沉浸式界面与动效、2D 彩色块状字符控制台、以及跨平台多房间 GUI/TUI 联机大厅；同时保留单人 3 档 Tybor、Original 86 / Atlas 102 / Ranger / 快速局扩展与 `V1.2-beta.2` 的全部规则修正与防误触体验。

### 主要新增与升级
- **官方美术轻量化与校验**：通过 [import_demo_assets.py](tools/import_demo_assets.py) 对照 `data.json` 完成 86 张可打/起始牌 + 16 张目标牌 1:1 映射校验；将 170 个官方资源从 76.75 MB 压缩至 **10.01 MB**（117 张 600×400 JPEG + 轻量 PNG）并通过 `assets/assets.qrc` 嵌入 `canopy_gui.exe`（扩展牌组自动回退 `QPainter` 程序化绘制）。同步在构建与打包脚本中部署 `imageformats/qjpeg.dll`。
- **桌游桌面、计分轨与全桌俯瞰**：封面页接入官方桌布、Logo 与三张扇形展示卡；棋盘升级为带尺寸缓存的木质桌布与 `availableSpot.png` 落点提示；新增 0–29 实体计分轨（`ScoreBoardWidget`，5 色棋子 + 同分防重叠堆叠 + 随机先手黑棋标）、开局 4 色选色（保持 Base 102 先锁起始面再看目标的官方遮挡顺序）、可滑出/收起的公共牌区（`T` 键，抽牌阶段自动展开，含暗堆牌背王国图与 7 枚官方资源图标）、2–4 人全桌俯瞰视图（`M` 键，点击可切正视角平移缩放），以及设置弹窗（3 档 UI 缩放 + 4 档动画速度）。
- **对局日志增量动效系统**：按下标增量读取 `Game::events()` 只读对局记录并统一受动画速度控制（关闭档零计时器，满足 `T22`）：计分棋子逐格抛物线跳跃、公共区滑出、手牌区折叠/展开（`H` 键）、手牌 Y 轴拟真翻牌、金卡资源门槛不足左右抖动、落牌弹性落位、`PointsEarned` 金色 `+N 分` 浮标、胜者结算 10 色彩带飘落。
- **2D 彩色块状字符控制台（TUI）**：`src/console/display.*` 升级为 9×5 块状 2D 动态裁剪棋盘（对角步长 `(6, 3)` 精确叠放），支持 `color`（ANSI 彩色 + Unicode 框线）、`unicode`（单色框线）、`ascii`（纯 7-bit）3 档模式；新增 `boards` 查看全员公开棋盘、`style` 实时切换、`l CARD f|b` 落点编号叠加、`--base` / `--style` 启动参数，真实终端自动启用 UTF-8 与 ANSI VT。
- **跨平台多房间联机与 GUI 大厅**：将 `src/lan/` 抽离为无 Qt 依赖的 Win32/POSIX 静态库 `canopy_lan`，完整保留原有 `--server` / `--join` 单房协议兼容，并新增 `--hub [PORT]` / `--hub-join HOST [PORT]` 多房间协议与 GUI `OnlinePage`：支持内置一键开服与复制本机局域网 IP、全局昵称唯一、多房间并发、Base 102 与按出牌时序同步的 `publicBoards`（严格隔离私有手牌与秘密目标）、等待房 4 色选色、心跳超时、掉线跳过回合（`Game::skipOfflineTurn`）、同昵称 `rejoin_room` 重连恢复现场、大厅与局内聊天（GUI 与 TUI 互通）。

### 五层解耦架构（LO02 可扩展性）
1. `canopy_rules`（`src/core/`）：纯 C++17 / STL 零依赖规则内核、纯值状态与 13 种 `GameEvent` 只读对局记录。
2. `canopy_console`（`src/console/`）：仅依赖 `canopy_rules`，负责 2D 块状字符棋盘与命令行交互。
3. `canopy_lan`（`src/lan/`）：Win32/POSIX socket 抽象 + `nlohmann/json`，零 Qt 依赖，`CANOPY_GUI=OFF` 同样可用。
4. `canopy_gui`（`src/gui/`）：Qt 6 Widgets 桌面端与联机大厅，通过 `assets.qrc` 嵌入压缩美术，扩展牌组无缝回退自绘。
5. `canopy_balance`（`balance/`）：独立多线程平衡模拟与验证工具。

### 实测与验收（2026-12-16）
| 检查项 | 实测结果 |
| :--- | :--- |
| `CANOPY_GUI=ON`（`build-v2`，Release，MinGW GCC + Ninja） | **CTest 17/17 通过**（34.29s），含新增 `v2_regression` 与 `lan_hub` |
| `CANOPY_GUI=OFF`（`build-v2-nogui`，Release，无 Qt） | **CTest 13/13 通过**（1.74s） |
| Demo 已知 6 处 Bug 专项回归（`tests/v2_regression.cpp`） | **8/8 断言通过**（85 号卡 3 永久资源、斜线断线不计分、平分比目标总分、随机先手、Base 闭角覆空角、末轮不回退、掉线跳过、2D 渲染 3 档模式） |
| 绿色发行包（`dist/Codex-Naturalis-V2.0-win64.zip` & `.exe`） | **23.32 MB**，共 52 个文件（含 `canopy_gui.exe`、`canopy_transects.exe`、Qt/MinGW DLL、`qwindows.dll`、`qjpeg.dll` 与许可） |
| 干净隔离环境解压实测（`%TEMP%`，清空 Qt 变量与开发 `PATH`） | `canopy_gui.exe --check` 退出码 `0`；`canopy_transects.exe --help` 退出码 `0` |
| 课程源码包预检（`python tools/export_course_zip.py --dry-run`） | **299 个文件，16.99 MB，0 个禁止二进制** |

---

## 历史记录

# Codex Naturalis V1.2-beta.2 · 本地玩法开发版

[差异表与判定依据](玩法差异与验收.md) · [基础开局](shots100/base-start.png) · [多资源](shots100/base-starter.png) · [位置目标](shots100/base-pattern.png)

- 新增基础 102 配置，取本地参考项目的机制数据，沿用 C++ 规则核心和 Qt 自绘界面。未复制 Java 代码、插画或音频。
- 旧角合法性、永久资源、四界门槛、按物和按角计分、定向目标分别与扩展隔离。基础起始面锁定后才展示手牌和目标。暗堆仅透露牌背王国。
- 默认图形练习和单人使用标准基础 Tybor，基础支持三档。控制台输入 base 进入，原命令和 LAN 保持兼容。新增 base_rules 与 GUI 基础局测试。
- 仍未核定跨目标复用、Tybor 缺牌回退、全套实体卡面。未进行新平衡实验、GUI 联机和美术换代。本地构建，未发布。

## 历史记录

# Codex Naturalis V1.2-beta.1

## 主分支更新

游戏显示名称统一为 Codex Naturalis。新增配图的首回合教程。已发布的 beta.1 下载文件保留原名，规则不变。

## V1.2-beta.1 · Windows x64 本地试玩版 · 2026-12-15

[试玩包](https://github.com/sryhorizon222gh/Codex-Naturalis-LO02/releases/download/v1.2-beta.1/Canopy-Transects-V1.2-beta.1-win64.zip) · [快速指南](distribution/快速指南.txt) · [构建与打包](Readme.md)

### 玩法与界面

- 练习沿用自动开局。正式局保留预览生成的同一个 Game。开局与棋盘可看指南和牌面详情，棋盘按 I 只读看牌，悬停手牌或明牌直接放大。
- 选牌提示区分资源缺口与无合法位置。补牌时标明可选范围。退出、关闭和再开局分别处理，取消退出保留进度，结算后可沿用设置换种子。
- 拦截双击、按键自动重复和拖动后的按钮释放。切页清除悬浮图、提示与未完成的棋盘按压。看牌、指南、目标和排行返回后保留选择、朝向与视野。
- 修正目标图片圆角底色。以四位长中文名检查开局、状态栏、排行和结算，扩展排行姓名区域并调整换行。
- Qt 6 Widgets、C++17、控制台与 LAN 协议沿用 alpha.4。逐字节比对 src/core 全部 13 个文件一致，牌表、计分、自动对手与平衡参数保持原样。仍使用原创 Codex Naturalis 牌组。

### 回归与截图

| 检查 | 实测结果 |
| --- | --- |
| MinGW GCC 15.2、Qt 6.8.3、Ninja、Release | CTest 14/14 通过，含原 13 组与新增 gui_safety |
| CANOPY_GUI=OFF | 独立构建通过，CTest 10/10 |
| GUI 完整对局 | Ranger Original 快速、标准 Tybor Atlas 经典、两人 Atlas 经典、四人 Original 快速。检查引擎胜者与结算显示 |
| GUI 操作 | 三档 Tybor 配置、三人开局及交接、取消关闭和放弃、详情不误抽、拖动和双击、连续两局练习与正式局重置。用封闭营地测试牌组检查缺资源、无落点、休整和僵局 |
| 引擎边界 | 多人同分比较及并列、Ranger 并列、Tybor 同分获胜、最后一轮、空牌堆与无进展收尾。未逐项强制生成 GUI 平局 |
| 试玩包 | 50 个文件，ZIP 完整性校验通过。本机临时目录解压，PATH 仅保留 Windows 系统目录，清除 Qt 等开发环境变量。正常启动与关闭返回 0。三个 Qt DLL、三个 MinGW DLL、qwindows.dll 均从解压目录加载。解压版 --check、--safety、--board 退出码均为 0 |

截图由实际 Qt 窗口抓取。最小 860×600、默认 1120×720、宽屏 1920×1080 均按逻辑像素检查。原生 150% 下 --check、--cards、--board、--safety 均返回 0。另以 Qt 缩放因子得到 100% 和 125% 有效缩放，核对 PNG 像素尺寸与关键界面。未切换 Windows 系统 DPI 或在多台显示器之间移动测试。

- [100% 棋盘](shots100/board.png) · [宽屏](shots100/wide.png) · [125% 长姓名](shots125/long-board.png) · [125% 目标](shots125/goals-small.png)
- [150% 开局](shots/opening-long.png) · [看牌](shots/inspect.png) · [落点预览](shots/board.png) · [补牌](shots/draw.png) · [排行](shots/ranking.png) · [交接](shots/handoff.png) · [四人结算](shots/result.png)

### 已知限制与后续

尚未在另一台电脑或干净 Windows 镜像实测，自动化代表局未穷举全部组合，也未进行新玩家可用性测试。GUI 仅支持本地游玩，无存档、音乐或联机大厅。建议 beta.2 先安排跨机解压和首次游玩测试，根据实际误操作优化引导。后续 GUI 联机需先核对公开状态及隐私协议。

---

以下为各历史版本记录，其中构建目录与命令对应当时的项目副本。

## V1.2-alpha.4 图形界面

双击 `build-alpha4\canopy_gui.exe`。请保留同目录的 Qt 和 MinGW DLL 以及 platforms 子目录。联机和模拟仍由 `canopy_transects.exe` 与 `canopy_balance.exe` 提供。

- 单人可选 Ranger 或三档 Tybor，Tybor 固定使用 Atlas 经典局。同机多人可选 2～4 人、两套牌组与两种节奏。
- 姓名留空使用默认名，同局重名会收到提示。开局预览调用 V1.1.4 规则核心生成营地和公共目标，重新发牌会换用新种子。点击「开始对局」沿用预览中的同一局。
- Esc 返回，F11 切换全屏。默认 1120 × 720，最小 860 × 600（逻辑像素）。
- 图形版支持本地完整对局，未提供联机大厅。下文的命令行玩法针对控制台版本。

### 开局与对局

选择「单人游戏」或「同机多人」，配置规则后生成开局预览，点击「开始对局」。查看起始手牌，选择营地正面或背面，再从两张秘密目标中保留一张，两项选完才能确认。按 Esc 暂停后可以继续选择。同机玩家按座位依次确认，全部确认后交给规则核心选定的先手。

「棋盘练习」保留为快捷入口，直接进入单人 Ranger 经典局，自动选营地背面和第一张秘密目标。

1. 点击底部手牌，按 F 或点「翻面」。金色虚线框表示当前牌面的合法位置。悬停可查看预计得分、覆盖角数与资源变化，橙色圆圈标记被覆盖的角。
2. 点击落点中央确认放牌。确认前可在棋盘上右键取消，或再点一次选中的手牌。按住左键拖动平移，滚轮缩放，空格适应全局。
3. 在右侧选择明牌或暗抽。悬停卡牌查看牌面信息，点击目标进度查看条件，悬停顶栏查看分数。单人对手自动行动，同机换手时由下一位玩家点击「继续」。
4. Esc 先取消选牌，再暂停。提前结束对局返回主菜单会放弃当前进度。

### 排行、目标与终局

- 点击「实时排行」可按当前分数查看名次。同分并列。点选玩家可缩放、平移其公开棋盘，手牌和秘密目标不会展示。Ranger 和 Tybor 使用收集机制，单人局显示它们的分数及各生境收集数量。
- 右侧显示目标完成组数与预计分数。点击「目标进度」查看数量目标下一组还缺的符号、位置目标的可行方向，以及按当前棋盘估算的总分。目标分可能随覆盖而变化，终局才计入总分。按 Esc 返回时保留原有选牌。
- 终局展示获胜者、结束原因、每位玩家的即时分、逐项目标组数与得分及总分。多人总分相同时先比较目标分，仍相同则并列。对战 Ranger 平分则并列，对战 Tybor 平分则 Tybor 获胜。
- [流程界面](src/gui/flow.cpp) 使用底层规则提供的开局、目标计算、公开事件和终局结果。

[棋盘](src/gui/boardview.cpp) 按出牌顺序叠放，使用规则核心的合法位置与预览结果。[对局界面](src/gui/table.cpp) 调用原有放牌、补牌、对手及结算流程。gui_board 使用固定种子测试 Ranger、Tybor 与四人同机局。从项目根目录运行 `.\build-alpha4\canopy_gui.exe --board build-alpha4` 可导出开局、棋盘、补牌、排行、目标与结算截图。

### 卡牌图鉴

从主菜单进入「卡牌图鉴」。左侧选择 Original 86 或 Atlas 102、多人或单人规则，以及营地、野外牌、调查牌或目标牌。点选牌名后可用左右方向键切换，F 翻面，Esc 返回。图鉴不影响开局配置，也不会读取玩家手牌。

- 卡角按左上、右上、右下、左下排列。圆圈表示可覆盖的空角，叉号表示封闭角。卡面上方显示即时分与奖励，下方显示资源条件。图标与中文说明对应。卡名在图鉴背面保留，方便查阅。
- 数量目标列出每组所需符号。位置目标按编号分别展示各个可行方向。切换规则时保留当前卡牌，便于比较 Summit 门槛和目标分值。
- [卡面绘制](src/gui/cardart.cpp) 使用 Qt 矢量图形动态生成四种生境风景、角标与图案，同类牌共享美术模板。[图鉴页面](src/gui/gallery.cpp) 读取规则核心的牌表和目标。
- gui_cards 遍历两套牌组、两种规则下的 648 个普通牌面与 52 个目标视图，检查列表数量、目标引用、翻面差异和切换行为。可执行 `canopy_gui.exe --cards build-alpha4` 导出代表性样张。该测试不逐像素验证所有图标的语义。

### 从源码构建 GUI

本机使用 Qt 6.8.3 MinGW 64 位 qtbase、GCC 15.2、Ninja。Qt SDK 位于此副本的 build-sdk，未写入系统 PATH。其他机器请安装对应的 Qt 6 Widgets 开发包并通过 CMAKE_PREFIX_PATH 指定 Qt 前缀，使用匹配的编译器。本地 build-sdk 不随源码提交。仅构建控制台和模拟器时追加 `-DCANOPY_GUI=OFF`，无需 Qt。

~~~powershell
cmake -S . -B build-alpha4 -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-alpha4 -j 6
ctest --test-dir build-alpha4 --output-on-failure
.\build-alpha4\canopy_gui.exe
~~~

Windows 构建后自动复制核心运行库和 qwindows 平台插件。gui_navigation 测试使用隐藏窗口，覆盖页面切换、独立 Tybor 设置、中文姓名、重名、四人快速局门槛及重新发牌。可通过 `canopy_gui.exe --check build-alpha4` 将导航视图保存到已存在的 build-alpha4 目录。这里只验证了本机 Release 构建，尚未制作跨机器发行包。

### V1.1.4 核心与控制台说明

## V1.1.4 平衡性测试

本版基于 V1.1.3，仅调整多人规则。两套牌组下 Understory、Dry Air、Four Habitats 每组分别为 1、1、2 分，三个位置目标接受左右镜像，仍禁止同一目标重复用牌。Atlas 多人 Summit 需要三个本生境和一个下一生境，快速多人局达 12 分触发收尾。其余模式维持 20 分。单人沿用旧规则。查看[实验结论与复现方法](balance/README.md)及[17,800 局统计报告](balance/report.md)。

独立开发目录，基于 V1.1.3。保留默认 Original 86 和 Ranger。详见 [Readme](Readme.md)。

## Atlas 102 与 Tybor

Atlas 为原创扩展牌组，按基础规则书的组件数量组织，并非经逐张核验的官方牌表。使用 `atlas` 切换，或者启动时传入 `--atlas`。联机房主示例为 `.\build-alpha4\canopy_transects.exe --server 3 5555 --atlas --quick`。加入者不传牌组选项，程序根据服务器状态选用牌表。两个牌组的数字 ID 含义不同，所有参与者应使用 V1.1.4，旧客户端会显示旧分值。

| 内容 | Original | Atlas |
|---|---:|---:|
| 营地 | 4 | 6，新增 Estuary 与 Highland |
| Field | 48 | 40，每生境十张，正面基础分调整为 0 或 1 |
| Survey | 24 | 40，每生境增加三张 Link 与一张 Summit |
| 目标 | 10 | 16，增加四个三同类生境目标、一个三种证据目标和一个双 Call 目标 |

Link 的正面得分为 1 加本次覆盖角数，Summit 正面要求三个本生境（单人四个）与一个下一生境，固定五分。两套牌组均已完成首轮模拟，仍需真人试玩。

### Tybor 行动

参照 [Bombyx 单人规则](https://studiobombyx.com/assets/CODEX_variante_FR.pdf) 并适配本项目符号。玩家先行动。开局先从洗好的 Field 中保留不同生境的牌，再创建公共市场和发牌。简单模式两种资源、零分，标准四种资源、零分，困难四种资源、四分。对手没有营地、手牌或秘密目标。

每轮玩家结束行动后，Tybor 依次处理 A、B 两列。每列最多取一张，取走后立即补位，左列新增资源立即参与右列判断。

1. 满足 Survey 需求时，弃掉该牌，只记印刷基础分，忽略其余加成，不消耗资源。
2. 否则优先将五分或匹配公共目标的 Survey 背面加入资源。原创混合目标按列出的生境或牌面物品匹配，位置目标按首个图案的锚点生境匹配。
3. 否则取 Field 背面作资源。缺牌约定为只剩 Survey 时将其作为资源，整列空则跳过，不抽暗牌替代。
4. 同一回合处理完两列后再推进轮次。终局仅人类结算目标，平分判 Tybor 获胜。行动原因记录为 TyborMove 事件。

## 模式与启动

| 入口 | 经典模式（默认） | 快速模式 |
|---|---|---|
| 本地人数菜单 | 输入 classic 或直接输入人数 | 输入 quick，回车后输入人数 |
| 命令行 | canopy_transects.exe | canopy_transects.exe --quick |
| 局域网服务端 | --server 2 5555 | --server 2 5555 --quick |
| 常规轮次 | 无固定上限 | 最多八轮，随后最后一轮 |
| 最后一轮 | 有牌则补 | 人类不补牌，Ranger 仍按原策略行动 |

联机模式由服务端指定，大厅显示模式。客户端沿用 --join 参数，推荐全部使用同一版本。两种模式都可在任一方达到本局分数线或两个暗牌堆均耗尽时提前收尾。补牌结束或无牌可补时检查，完成本轮后从先手开始再各行动一次。首次触发后不重复触发。同一行动同时满足多个条件时，分数优先于牌堆耗尽，牌堆耗尽优先于轮数上限。没有其他终局原因且全轮无放牌、无取牌时直接结算，优先于轮数上限。

## 落牌、计分和事件

- [RuleConfig](src/core/rules.hpp) 集中定义模式、目标分、轮数、最后一轮补牌策略及起手和目标数量。起手两张 Field、一张 Survey，公共目标两张，秘密目标二选一。数量是编译期规格。
- 在放牌阶段输入 `l 1 f` 或 `l 1 b` 查询第一张牌正面或背面。每个坐标显示即时分和覆盖角数。查询不提交操作，不改变回合或产生事件。
- [Board](src/core/board.cpp) 用放置前可见资源检查门槛，扣掉被覆盖的角并加入新牌中心和四角，得到放置后的可见符号。Evidence 按此结果计分。合法位置回包中的 previews 与 positions 顺序一致，包含 points、covers、after，仅回复当前行动者。
- 同一位置目标内选取互不重叠的最大组合，不同目标独立计分。多人先比较总分，再比较目标得分，仍相同则共享胜利。Ranger 沿用原单人平局规则。
- [Game::events()](src/core/game.hpp) 提供按提交顺序追加的只读事件序列。消费者保存下一个下标，动作完成后按下标读取新增事件，不跨动作持有元素引用。事件保留到本局销毁，不写磁盘。
- GameStarted、CampPlaced、CardPlaced、CornerCovered、ResourceChanged、PointsEarned、CardDrawn、PlayerRested、TurnChanged、EndTriggered、FinalRoundStarted、GameFinished 分别记录开局、营地、落牌、覆盖、资源变化、得分、补牌、休整、行动者变化、终局触发、最后一轮与结算。非法动作不追加事件。
- CardDrawn 只含座位和来源，不含暗抽牌号。手牌和秘密目标仍通过各座位的私有状态获取。联机继续使用服务端快照，未广播事件序列。事件接口尚未接入动画、成就或回放文件。

## 开一局

在 V1.1.4 目录的 PowerShell 中启动服务器。这里开两人局，默认 TCP 端口是 `5555`。

```powershell
.\build-alpha4\canopy_transects.exe --server 2
```

房主在另一个 PowerShell 窗口先加入，输入昵称。

```powershell
.\build-alpha4\canopy_transects.exe --join 127.0.0.1
```

其他玩家把同一个 `canopy_transects.exe` 复制到各自的 Windows 电脑。比如放在当前目录，房主的局域网地址为 `192.168.1.23`，就运行下面的命令并输入昵称。用房主电脑的 `ipconfig` 查看实际 Wi-Fi 或以太网 IPv4 地址。连接时需要允许其他设备访问房主的私有网络 TCP 端口。

```powershell
.\canopy_transects.exe --join 192.168.1.23
```

到齐后，房主输入 `start`。也可以用 `--server 3 5560` 开三人局并换端口，所有客户端在 IP 后加上 `5560`。MinGW Release 程序可直接复制到另一台 Windows 电脑运行，所用的 MinGW 运行库已静态链接。

| 游戏阶段 | 输入示例 | 含义 |
| --- | --- | --- |
| 开局选择 | `b 1` | 营地用背面，选择第 1 个候选个人目标 |
| 查询位置 | `l 1 b` | 查看第 1 张手牌用背面时的合法坐标 |
| 放置 | `p 1 b 1 1` | 把第 1 张手牌背面放在 `(1,1)` |
| 补牌 | `3` | 按画面上的编号选择，`3` 是 Field 暗牌堆 |
| 休息 | `rest` | 画面提示无合法放置时使用 |
| 退出 | `q` 或 `Ctrl+C` | 命令提示处可输入 `q`，等待其他玩家时可按 `Ctrl+C` |

## 玩家数据与改动范围

- 客户端使用房主 IP 和端口建立连接，入房时提交昵称。游戏动作提交营地牌面和目标序号、实际牌 ID 和放置坐标，或补牌来源。动作附带当前状态版本。服务器从 TCP 连接识别座位，拒绝越权、过期或非法动作。
- 公共状态包括玩家名单、轮次、行动者、阶段、即时分、手牌数量、公开目标、明牌和暗牌堆剩余数量。服务器按座位单独发送手牌、地图和个人目标；从暗牌堆抽到的牌号只在抽牌玩家的手牌中出现。洗牌种子和牌堆顺序保存在服务器。
- `src/lan/` 加入房间、Winsock TCP、逐行 JSON 协议和联机客户端。`Game` 新增按座位读取的接口，复用现有放置、抽牌、计分和终局规则。两种控制台模式共用牌面与目标的显示函数。
- JSON 解析使用随项目提供的 nlohmann/json 3.12.0 单头文件。许可证位于 `third_party/nlohmann/LICENSE.MIT`。构建时使用本地文件。 [上游版本与校验值](https://github.com/nlohmann/json/releases/tag/v3.12.0)

## 连接与掉线

房主服务器一次承载一局，结算后退出。开局前退出会释放座位，房主退出时由下一位已加入的玩家接任。开局后检测到玩家掉线，服务器会向其余玩家发送通知并结束本局。网络突然中断时，TCP 检测需要时间。若客户端正在等待键盘输入，会在继续提交命令时处理连接结束。V1.1.4 采用 TCP 明文，适用于可信局域网。

## 构建和验证

从 V1.1.4 目录构建到 `build-alpha4`，该目录的 CMake 缓存对应新版路径。

```powershell
cmake -S . -B build-alpha4 -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-alpha4
ctest --test-dir build-alpha4 --output-on-failure
```

## V1.1.4 验证记录

Windows、MinGW GCC 15.2、Ninja、Release 构建。CTest 10/10 通过，组名为 board、scoring、market、multiplayer、solo、console、revision、tybor、lan 和 simulation。Windows 配置时需找到 Python 3 才会注册 lan 组。

- [revision](tests/revision.cpp) 覆盖封闭营地导致全员停滞、先手及末位触发、分数和牌堆及上限同时触发、事件顺序、非法操作无事件、资源预览与实际落牌一致。1～4 人 × 两种模式 × 十个种子，共 80 组条件，每组分别读取和不读取事件各运行一局，比较操作轨迹与结算分数。共 160 局，用于回归验证，不代表平衡性测试。
- [tybor](tests/tybor.cpp) 三档各 50 个种子，共 150 局背面放置回归，另含三档控制台脚本、完整平局、资源更新、取牌优先级与缺牌测试。
- [lan](tests/lan.py) 在本机 TCP 回环完成两套牌组、两种模式各 2、3、4 人对局，验证私有信息、合法落点预览、过期请求、越权、分包与断线。两种模式均使用实际控制台客户端跑到结算。未测试两台实体电脑。

### 设计稿 T01～T24 验收映射

| 编号 | 场景 | 覆盖证据或范围 |
|---|---|---|
| T01 | 起始卡正反面 | board、console |
| T02～T04 | 空悬、封闭角、多角覆盖 | board |
| T05～T07 | 门槛不足、覆盖门槛资源、背面永久资源 | board、revision |
| T08～T09 | 提前补牌和明牌补位 | multiplayer、market |
| T10～T11 | 单堆与双堆耗尽 | market、multiplayer、lan |
| T12～T13 | 先手及末位触发、轮次边界 | multiplayer、revision |
| T14 | 基础分和牌面奖励 | board、revision |
| T15 | 重叠组合、跨目标复用 | scoring、revision |
| T16～T17 | 多人目标分决胜及共享胜利 | multiplayer |
| T18 | Tybor 同分 | tybor 组通过完整 0 比 0 对局验证严格胜负 |
| T19 | 无合法行动及僵局 | revision |
| T20～T21 | 非本人操作和联机隐私 | multiplayer、lan |
| T22 | 关闭表现层不影响结果 | 部分覆盖。revision 验证事件读取不影响游戏，动画和成就开关尚未实现 |
| T23 | 相同配置与种子的可复现性 | revision，同构建环境内验证 |
| T24 | 结算后拒绝操作 | multiplayer、revision |
