# 本机 Codex 配置盘点与迁移

盘点日期 2026-12-18。源机为 Windows，用户目录为 `C:\Users\qfl33`。本文按另一台 Windows 电脑编写。

## 迁移顺序

1. 安装 Codex 桌面版并使用同一个 ChatGPT 账号及工作区登录。源机桌面包为 `OpenAI.Codex 26.1215.2850.0`，Primary Runtime 包为 `26.1216.1161.0`。独立 npm CLI 实测为 `codex-cli 0.177.3`，需要 CLI 时可用 `npm install -g @openai/codex@0.177.3` 安装。版本来源为 Windows Appx 清单和 `codex --version`。
2. 启动一次桌面版，让安装包、内置市场和 MCP 本机配置生成，然后完全退出。备份目标机原配置。将附录 TOML 中的模型、桌面、功能、记忆和 Windows 设置合并到目标机的 `%USERPROFILE%\.codex\config.toml`。调整用户名、工作区盘符、技能路径和项目路径。由目标机生成的市场路径、`notify`、`node_repl` 和浏览器校验值使用目标机版本。
3. 从源机复制 `%USERPROFILE%\.codex\AGENTS.md`、`rules\`、两个用户自建技能的整个目录，以及 `%USERPROFILE%\.agents\skills\` 和同级 `.skill-lock.json`。保留目录层级、辅助脚本和引用文件。系统技能 `.codex\skills\.system` 随目标机版本提供。
4. 在桌面插件页按下表恢复插件，按需连接 GitHub 等账号。复制项目文件夹并重新添加到侧栏，保留各项目自己的 `AGENTS.md`、`.codex` 和 `.agents`。技能内的本地路径也要映射，例如数据结构站点在 `E:\数据结构\数据结构教学\index.html`。
5. 重启新机 Codex，核对模型、推理档位、记忆开关、字体、插件状态和技能列表。在 CLI 可运行 `codex --version`、`codex mcp list`，然后新开会话试用一个自定义技能、一个文档插件及浏览器。检查项目是否打开到了预期目录。

## 插件与市场

来源为 `.codex\config.toml` 的插件开关及 `.codex\plugins\cache\<市场>\<插件>\<版本>`。缓存行表示文件存在。账户侧状态请在新机插件页复核。

| 市场 | 插件 | 缓存版本 | TOML 状态 |
| --- | --- | --- | --- |
| openai-bundled | browser | 26.1215.22330 | true |
| openai-bundled | codex-app-tools | 26.1215.22330 | true |
| openai-bundled | computer-use | 26.1215.22330 | true |
| openai-bundled | plan | 0.45.2 | true |
| openai-bundled | unified-computer-use | 26.1215.22330 | true |
| openai-bundled | visualize | 1.1.0 | true |
| openai-curated-remote | andrej-karpathy-skills | 1.0.0 | false |
| openai-curated-remote | github | 0.1.13-77c10e110b37 | 无显式开关 |
| openai-curated-remote | openai-templates | 0.1.1 | 无显式开关 |
| openai-curated-remote | pages | 0.1.50 | 无显式开关 |
| openai-curated-remote | plugin-creator | 0.1.28 | 无显式开关 |
| openai-curated-remote | plugin-management | 0.1.2-proactive.1 | 无显式开关 |
| openai-curated-remote | sites | 1.1.7 | 无显式开关 |
| openai-curated-remote | video-tool | 0.3.6 | 无显式开关 |
| openai-curated-remote | visualize | 1.1.1 | 无显式开关 |
| openai-curated-remote | work-pets | 0.1.10 | false |
| openai-curated-remote | write-like-me | 0.1.1 | 无显式开关 |
| openai-primary-runtime | documents | 26.1216.11921 | true |
| openai-primary-runtime | pdf | 26.1216.11921 | true |
| openai-primary-runtime | presentations | 26.1216.11921 | true |
| openai-primary-runtime | spreadsheets | 26.1216.11921 | true |
| openai-primary-runtime | template-creator | 26.1216.11921 | true |

本会话实际提供了 GitHub、Pages/ChatGPT Space、Sites、Plugin Management、Plugin Creator、Video Understanding 和 Writing Style 等工具。账户、工作区、远程插件和会话模式会影响工具可用性，工具可见也不能证明第三方账户已连接。

## 技能

技能来源为各目录的 `SKILL.md`。第三方仓库及提交取自 `%USERPROFILE%\.agents\.skill-lock.json`。本机目录是复刻当前文件版本的首选来源，锁文件可能保留已移除技能的记录。

| 本机相对路径 | 来源 | 状态 |
| --- | --- | --- |
| `.agents\skills\academy-guide\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\algorithmic-art\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\brainstorming\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\brand-guidelines\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\canvas-design\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\claude-api\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\diagnosing-superpowers\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\discernment-nudge\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\dispatching-parallel-agents\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\doc-coauthoring\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\docx\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\executing-plans\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\find-skills\SKILL.md` | `vercel-labs/skills`  | 无显式禁用 |
| `.agents\skills\finishing-a-development-branch\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\frontend-design\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\gitnexus-cli\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-debugging\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-exploring\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-guide\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-impact-analysis\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-lfg\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-pdg-query\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-plan\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-pr-swarm-review\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-refactoring\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-review\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-taint-analysis\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\gitnexus-work\SKILL.md` | `abhigyanpatwari/GitNexus`  | TOML 显式禁用 |
| `.agents\skills\internal-comms\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\karpathy-guidelines\SKILL.md` | 本机目录，锁文件无匹配项 | 无显式禁用 |
| `.agents\skills\mcp-builder\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\pdf\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\pptx\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\receiving-code-review\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\requesting-code-review\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\skill-creator\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\slack-gif-creator\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\subagent-driven-development\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\systematic-debugging\SKILL.md` | `obra/superpowers`  | 无显式禁用 |
| `.agents\skills\template-skill\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\test-driven-development\SKILL.md` | `obra/superpowers`  | 无显式禁用 |
| `.agents\skills\theme-factory\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\using-git-worktrees\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\using-superpowers\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\verification-before-completion\SKILL.md` | `obra/superpowers`  | 无显式禁用 |
| `.agents\skills\web-artifacts-builder\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\webapp-testing\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.agents\skills\writing-plans\SKILL.md` | `obra/superpowers`  | 无显式禁用 |
| `.agents\skills\writing-skills\SKILL.md` | `obra/superpowers`  | TOML 显式禁用 |
| `.agents\skills\xlsx\SKILL.md` | `anthropics/skills` c82f95bc9d46711013adb11f692bcd915f559ce0 | 无显式禁用 |
| `.codex\skills\data-structure-tutor\SKILL.md` | 本机自定义 | 无显式禁用 |
| `.codex\skills\readable-plan-formatter\SKILL.md` | 本机自定义 | 无显式禁用 |
| `.codex\skills\.system\create-statusline\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\imagegen\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\match-settings-to-the-task\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\openai-docs\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\review-agent\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\skill-creator\SKILL.md` | Codex 系统内置 | 无显式禁用 |
| `.codex\skills\.system\skill-installer\SKILL.md` | Codex 系统内置 | 无显式禁用 |

插件自带技能来自对应版本的插件目录。以下枚举缓存内的技能文件，实际加载范围取决于插件状态和会话。

- `plugins\cache\openai-bundled\computer-use\26.1215.22330\skills\computer-use\SKILL.md`
- `plugins\cache\openai-bundled\plan\0.45.2\skills\plan\SKILL.md`
- `plugins\cache\openai-bundled\visualize\1.1.0\skills\visualize\SKILL.md`
- `plugins\cache\openai-curated-remote\andrej-karpathy-skills\1.0.0\skills\karpathy-guidelines\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-analytics-dashboard\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-business-review\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-design-report\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-experiment-analysis\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-financial-budget\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-investment-committee-memo\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-legal-memorandum\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-market-trends-report\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-minimal-letterhead\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-operating-calendar\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-operating-review\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-project-kickoff\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-project-tracker\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-sales-pipeline\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-simple-dark-mode\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-simple-light-mode\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-strategy-memorandum\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-system-design\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-team-alignment\SKILL.md`
- `plugins\cache\openai-curated-remote\openai-templates\0.1.1\skills\artifact-template-three-statement-forecast\SKILL.md`
- `plugins\cache\openai-curated-remote\pages\0.1.50\skills\maintain-space\SKILL.md`
- `plugins\cache\openai-curated-remote\pages\0.1.50\skills\manage-schedules\SKILL.md`
- `plugins\cache\openai-curated-remote\pages\0.1.50\skills\organize-space\SKILL.md`
- `plugins\cache\openai-curated-remote\pages\0.1.50\skills\page-comments\SKILL.md`
- `plugins\cache\openai-curated-remote\pages\0.1.50\skills\write-page\SKILL.md`
- `plugins\cache\openai-curated-remote\plugin-creator\0.1.28\skills\create-plugin\SKILL.md`
- `plugins\cache\openai-curated-remote\plugin-creator\0.1.28\skills\create-plugin\assets\starter-plugin\skills\starter-workflow\SKILL.md`
- `plugins\cache\openai-curated-remote\plugin-creator\0.1.28\skills\prepare-plugin-submission\SKILL.md`
- `plugins\cache\openai-curated-remote\plugin-creator\0.1.28\skills\update-plugin\SKILL.md`
- `plugins\cache\openai-curated-remote\plugin-management\0.1.2-proactive.1\skills\plugin-management\SKILL.md`
- `plugins\cache\openai-curated-remote\sites\1.1.7\skills\sites\SKILL.md`
- `plugins\cache\openai-curated-remote\sites\1.1.7\skills\sites-remix\SKILL.md`
- `plugins\cache\openai-curated-remote\video-tool\0.3.6\skills\video-understanding\SKILL.md`
- `plugins\cache\openai-curated-remote\visualize\1.1.1\skills\visualize\SKILL.md`
- `plugins\cache\openai-curated-remote\work-pets\0.1.10\skills\create-pet\SKILL.md`
- `plugins\cache\openai-curated-remote\work-pets\0.1.10\skills\pets\SKILL.md`
- `plugins\cache\openai-curated-remote\work-pets\0.1.10\skills\update-pet\SKILL.md`
- `plugins\cache\openai-curated-remote\write-like-me\0.1.1\skills\write-like-me\SKILL.md`
- `plugins\cache\openai-primary-runtime\documents\26.1216.11921\skills\documents\SKILL.md`
- `plugins\cache\openai-primary-runtime\pdf\26.1216.11921\skills\pdf\SKILL.md`
- `plugins\cache\openai-primary-runtime\presentations\26.1216.11921\skills\presentations\SKILL.md`
- `plugins\cache\openai-primary-runtime\spreadsheets\26.1216.11921\skills\excel-live-control\SKILL.md`
- `plugins\cache\openai-primary-runtime\spreadsheets\26.1216.11921\skills\spreadsheets\SKILL.md`
- `plugins\cache\openai-primary-runtime\template-creator\26.1216.11921\skills\template-creator\SKILL.md`

## 项目、全局规则和本机状态

下列侧栏项目来自 `.codex\.codex-global-state.json` 的 `local-projects`。附录的 `[projects.*]` 则是 TOML 中记录的信任路径。

- 工程化学 — `E:\工程化学`
- 模拟电路 — `D:\模拟电路`
- 数据结构 — `C:\Users\qfl33\.codex\.chatgpt-projects\g-p-6aaf604a58948191a9be5d1e9aa7de46`
- 数据结构 — `E:\数据结构`
- 数字电路 — `C:\Users\qfl33\.codex\.chatgpt-projects\g-p-6aa921c741cc8191b570c3e71efd9ec8`
- 数字电路 — `E:\数字电路`
- 算法与编程 — `D:\ClionProjects\cppmaster`、`E:\数据结构`
- 项目 — `D:\项目`
- 英语 — `E:\六级历年真题资料`
- 智能搬运小车 — `C:\Users\qfl33\Documents\ChatGPT\智能搬运小车`
- CS03 — `D:\CS03`

全局规则来自 `.codex\AGENTS.md`（原文见附录）和 `.codex\rules\default.rules`（原文见附录）。项目级指令跟随各项目。源机当前会话使用 PowerShell，权限配置为 unrestricted，审批为 never；这是会话提供的权限信息，附录 TOML 另记录 `[windows] sandbox = "elevated"`。在目标机按需要从桌面权限界面选择。

桌面状态还存于 `.codex-global-state.json` 和同名 SQLite。项目排序、置顶、窗口坐标、阅读状态和草稿属于此类。通过新机界面重建所需项，窗口坐标按目标机的屏幕调整。下方为 JSON 中读取到的若干显式桌面标志，界面是否提供对应开关取决于版本。

- `computer-use-bundled-plugin-auto-install-disabled` = `false`
- `electron-avatar-overlay-open` = `false`
- `electron-desktop-otraces-sample-rate` = `0`
- `electron-initial-follow-up-queue-mode` = `"queue"`
- `electron-internal-update-cdn-enabled` = `false`
- `electron-openai-mcp-form-elicitations-enabled` = `false`
- `electron-prefer-mxc-enabled` = `true`
- `electron-windows-core-runtime-frameworks-enabled` = `true`
- `electron-windows-primary-runtime-frameworks-enabled` = `true`
- `electron-wsl-remote-connections-migration-enabled` = `false`
- `use-copilot-auth-if-available` = `false`

## 登录、MCP、记忆与历史

- 本机 TOML 唯一显式 MCP 是 `node_repl`，用于桌面运行时。附录记录程序路径、版本、超时、环境变量名和信任配置。插件注入的 MCP 通过对应插件及账户恢复。
- `.codex\.env` 的变量名为 `HTTP_PROXY`、`HTTPS_PROXY`。按目标机需求重新设置值。登录用目标机重新授权，认证文件 `auth.json`、系统凭据、沙箱密钥和设备标识由目标机生成。
- 记忆的三个开关见附录。记忆内容、聊天、附件和本地数据库属于用户数据，来源包括 `memories_v2\`、`memories\`、`sessions\`、`archived_sessions\` 及相关 SQLite。本文记录位置，未导出内容。需要历史时先核对同账号可以看到的范围和目标机版本支持的迁移方式。
- 本机发现 Git、Node、Python 和 uv。技能如调用这些依赖，在目标机安装并确保相应命令可从 PowerShell 解析。自动化、账户侧连接和服务端偏好须在同账号同工作区界面复核。

## 附录

### 源机 config.toml

此快照用于逐项对照。WindowsApps 路径、设备管道、浏览器校验和及绝对路径随目标机而变。

```toml
model = "gpt-6.2-sol"
model_reasoning_effort = "low"

personality = "pragmatic"
service_tier = "default"

web_search = "live"

notify = [ "C:\\Program Files\\WindowsApps\\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\\app\\resources\\cua_node\\bin\\node_modules\\@oai\\sky\\bin\\windows\\codex-computer-use.exe", "turn-ended" ]

[marketplaces.openai-bundled]
source_type = "local"
source = '\\?\C:\Users\qfl33\.codex\.tmp\bundled-marketplaces\openai-bundled'

[marketplaces.openai-primary-runtime]
source_type = "local"
source = '\\?\C:\Users\qfl33\.cache\codex-runtimes\codex-primary-runtime\plugins\openai-primary-runtime'

[plugins."visualize@openai-bundled"]
enabled = true

[plugins."documents@openai-primary-runtime"]
enabled = true

[plugins."pdf@openai-primary-runtime"]
enabled = true

[plugins."spreadsheets@openai-primary-runtime"]
enabled = true

[plugins."presentations@openai-primary-runtime"]
enabled = true

[plugins."template-creator@openai-primary-runtime"]
enabled = true

[plugins."codex-app-tools@openai-bundled"]
enabled = true

[plugins."browser@openai-bundled"]
enabled = true

[plugins."unified-computer-use@openai-bundled"]
enabled = true

[plugins."computer-use@openai-bundled"]
enabled = true

[plugins."plan@openai-bundled"]
enabled = true

[features]
js_repl = false
memories = true
local_thread_store_compression = false

[mcp_servers.node_repl]
args = []
command = 'C:\Program Files\WindowsApps\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\app\resources\cua_node\bin\node_repl.exe'
env_vars = ["BROWSER_USE_ACCESS_EXECUTOR_ID", "BROWSER_USE_ACCESS_PIPE_PATH", "BROWSER_USE_ACCESS_VERIFYING_IDENTITY", "CODEX_WINDOWS_REGISTERED_CORE"]
startup_timeout_sec = 120

[mcp_servers.node_repl.env]
NODE_REPL_NATIVE_PIPE_CONNECT_TIMEOUT_MS = "1000"
NODE_REPL_NODE_MODULE_DIRS = 'C:\Program Files\WindowsApps\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\app\resources\cua_node\bin\node_modules'
NODE_REPL_NODE_PATH = 'C:\Program Files\WindowsApps\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\app\resources\cua_node\bin\node.exe'
NODE_REPL_TRUSTED_CODE_PATHS = 'C:\Users\qfl33\.codex;C:\Program Files\WindowsApps\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\app\resources\cua_node\bin\node_modules'
CODEX_HOME = 'C:\Users\qfl33\.codex'
BROWSER_USE_AVAILABLE_BACKENDS = "chrome,iab,mcpapps"
BROWSER_USE_TINYSKY_ENABLED = "1"
NODE_REPL_INSTRUCTIONS_USE_CASE_BROWSER = ""
NODE_REPL_INSTRUCTIONS_USE_CASE_CHROME = ""
BROWSER_USE_CODEX_APP_BUILD_FLAVOR = "prod"
BROWSER_USE_CODEX_APP_VERSION = "26.1215.22330"
NODE_REPL_TRUSTED_SERVICES = '{"browser":"C:/Users/qfl33/.codex/plugins/cache/openai-bundled/browser/26.1215.22330/scripts/browser-service.mjs","sky":"@oai/sky/service"}'
SKY_CUA_NATIVE_PIPE = "1"
SKY_CUA_NATIVE_PIPE_DIRECTORY = '\\.\pipe\codex-computer-use-72732562-dcb0-457c-9e78-2e0193eef11d'
CODEX_CLI_PATH = 'C:\Program Files\WindowsApps\OpenAI.Codex_26.1215.2850.0_x64__2p2nqsd0c76g0\app\resources\codex.exe'
NODE_REPL_UNTRUSTED_ENV_ALLOWLIST = "CODEX_WINDOWS_REGISTERED_CORE"
NODE_REPL_LAZY_TRUSTED_WORKER = "0"
SKY_ENABLE_AUDIO = "1"
NODE_REPL_ENABLE_AUDIO = "1"
SKY_AUDIO_MODEL_ALLOWLIST = '["gpt-6.3-astra"]'
NODE_REPL_INSTRUCTIONS_USE_CASE_COMPUTER_USE = ""

[shell_environment_policy.set]
NODE_REPL_TRUSTED_BROWSER_CLIENT_SHA256S = "8e172ec9f458f2e636fc69a1b8c68c217f6bb8d10c41f70a05a0878b73863701"

[desktop]
conversationDetailMode = "STEPS_COMMANDS"
ambient-suggestions-enabled = true
followUpQueueMode = "steer"
show-context-window-usage = true
sansFontSize = 16
enabled-reasoning-efforts = ["low", "medium", "high", "xhigh", "ultra", "max"]
codeFontSize = 20
composerPlainTextMode = false
toys-confetti-enabled = false
notifications-sound = "none"
migratedFollowUpQueueToSteer = false
projectlessWorkspaceRoot = 'D:\Codex'
notifications-dot-enabled = true

[desktop.appearanceLightChromeTheme]
accent = "#339cff"
contrast = 0
ink = "#1a1c1f"
opaqueWindows = false
surface = "#ffffff"

[desktop.appearanceLightChromeTheme.fonts]

[desktop.appearanceLightChromeTheme.semanticColors]
diffAdded = "#00a240"
diffRemoved = "#ba2623"
skill = "#924ff7"

[windows]
sandbox = "elevated"

[projects.'c:\users\qfl33\documents\codex\2026-08-01\u-b']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-02\urdf-planar-move-5kg-lidar-gazebo']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-04\windows-c']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-09\ze']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-10\pcb-pcb-xt60-10a-xl4015-dc']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\chatgpt\智能搬运小车']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-19\ni-h']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-20\w']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-20\n-k-h']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-22\f201-pptc-0-75-a-6']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-22\4-can-l1-act45b-510-2p']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-24\fen']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-25\zhe']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-08-27\zh']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-04\zhe']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-07\openai-gpt-6-astra-eric-provencher']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-07\fen']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-07\new-chat']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-08\zong']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-11\realtime-voice-chat']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-12\wo']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-20\new-chat']
trust_level = "trusted"

[projects.'d:\cpp-master']
trust_level = "trusted"

[projects.'c:\users\qfl33\documents\codex\2026-09-23\500-3d-mgn7c-x20-1-2']
trust_level = "trusted"

[projects.'d:\clionprojects\cppmaster']
trust_level = "trusted"

[projects.'E:\六级历年真题资料']
trust_level = "trusted"

[projects.'E:\数据结构']
trust_level = "trusted"

[projects.'D:\算法project']
trust_level = "trusted"

[projects.'C:\Users\qfl33\Documents\ChatGPT\AI']
trust_level = "trusted"

[projects.'C:\Users\qfl33\Desktop\Codex-Naturalis']
trust_level = "trusted"

[projects.'C:\Users\qfl33\Desktop\AI']
trust_level = "trusted"

[projects.'E:\数学']
trust_level = "trusted"

[projects.'E:\Casier-Intelligent-CS03']
trust_level = "trusted"

[projects.'E:\xuexitong-assistant-main']
trust_level = "trusted"

[memories]
generate_memories = true
use_memories = true

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\brainstorming\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\diagnosing-superpowers\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\dispatching-parallel-agents\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\executing-plans\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\finishing-a-development-branch\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\receiving-code-review\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\requesting-code-review\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\subagent-driven-development\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\using-git-worktrees\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\using-superpowers\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\writing-skills\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-cli\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-debugging\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-exploring\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-guide\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-impact-analysis\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-lfg\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-pdg-query\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-plan\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-pr-swarm-review\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-refactoring\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-review\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-taint-analysis\\SKILL.md"
enabled = false

[[skills.config]]
path = "C:\\Users\\qfl33\\.agents\\skills\\gitnexus-work\\SKILL.md"
enabled = false

[plugins."andrej-karpathy-skills@openai-curated-remote"]
enabled = false

[plugins."work-pets@openai-curated-remote"]
enabled = false
```

### AGENTS.md

````text
# 个人工作偏好

这些是全局默认偏好；当前任务的明确要求和适用的项目规则可进一步限定它们。遵守运行环境的权限、工具契约和安全要求。

## 执行与完成

- 默认用简体中文，先回答当前具体问题或说明结果，再给必要依据。简单任务简短回答；复杂任务保留判断所需的细节，不套固定章节或总结模板。
- 对已授权的任务直接完成实施、必要验证和交付。自行决定可逆的常规细节；只有缺失信息会实质改变结果或授权范围时才提问，并继续不依赖回答的工作。
- 开始时从请求推断完成标准。完成实施后继续处理本次变更引起的问题，直至结果可用、适当检查通过，或遇到具体外部阻碍。不要把初稿、计划或“可以继续”当作完成，也不要扩大到无关改进。
- 沿用本次任务中已有的授权。确需审批时，先完成能够独立完成的准备，再说明具体待批准动作和影响；不要因技能中的模糊建议重新索取已有授权。不得以本文件绕过权限控制。

## 上下文与技能

- 按当前问题读取必要文件和相关引用。小改动无需先扫描整个仓库、建立完整目录图或阅读全部文档；发现依赖或证据缺口再扩大范围。用户明确要求通读的材料必须完整阅读，读取不全时如实说明。
- 根据实际任务选择技能。为审计而阅读 SKILL.md 不等于启动该技能的制作、发布或安装流程；仅提及工具、文件类型或插件也不自动扩大任务。多分支技能只加载相关分支需要的资料。
- 本人的明确任务要求优先于技能中的通用流程和风格建议。若技能确实导致暂停、额外确认或偏离目标，指出文件、具体条款及适用原因；保留真实的工具契约、数据保护和授权边界。
- 创建文档、幻灯片或表格时，优先使用我提供的参考；未提供样式时自行选用适合用途的简洁样式。只有我要求挑选模板或视觉方案时才打开选择流程。已有文件的局部修改保留原有风格。

## 验证与协作

- 验证范围与改动及其依赖相称，完成项目要求的检查。检查通过后，仅在新增变更、失败或具体未解决疑点出现时重复或扩大验证；不为低影响修改增加只复述实现的测试。
- 对文档等排版产物，合并相关编辑后再渲染检查。新建或大幅改版检查完整最终产物；局部修改检查受影响内容及可能的分页、公式或布局连锁影响。保留最终交付所需的格式和视觉检查，不能把未运行的检查说成通过。
- 子代理仅在用户或适用项目规则明确要求，且当前环境允许时使用。分工应有独立、有限的任务；工具的并行读取不需要另建任务。
- 进度更新只说明有用的发现、剩余不确定性和下一步；最终说明实际完成内容、验证结果及仍存在的限制。把文件已保存、已被加载和行为已验证区分开。
````

### rules\default.rules

````text
prefix_rule(pattern=["Invoke-WebRequest", "-Uri"], decision="allow")
````
