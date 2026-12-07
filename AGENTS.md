# DivaDSCTimeline — Agent 协作与开发规范

本项目为面向《初音未来 Project DIVA Mega Mix+》（Windows x64 / PC 1.03 / DivaModLoader）的 **DSC 多轨 Timeline 游戏内预览器**：DML 插件在游戏画面上以 ImGui 悬浮层显示 Timeline，并与游戏播放头逐帧同步；同一套代码另编译离线 `DivaDSCTimelinePreview.exe`。本地开发模式，直接复用父目录 `DivaResearcher` 的共享规范、逆向资料与工具链。

> 2026-12-06 起取消网页前端与 WebSocket / 本地 IPC：预览器与游戏同进程，直接读取游戏状态。

## 1. 必读起步文档（按顺序）

0. **现状与交接（新对话先读）**：[docs/STATUS.md](docs/STATUS.md)
1. **本项目方案书**：[../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md](../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md)
2. **DSC 定义（以 ReDIVA 为准，只读）**：
   - 指令名与参数个数：[../shared/thirdparty/ReDIVA/src/KKdLib/dsc.cpp](../shared/thirdparty/ReDIVA/src/KKdLib/dsc.cpp)（FT 表 107 个 opcode；文件头签名 ≥ `0x10101514` 用 `length` 列，否则用 `length_old` 列，见 `dsc::parse`）
   - 参数语义：[../shared/thirdparty/ReDIVA/src/ReDIVA/pv_game/pv_game_pv_data.cpp](../shared/thirdparty/ReDIVA/src/ReDIVA/pv_game/pv_game_pv_data.cpp)（`pv_game_pv_data::dsc_ctrl` 逐 opcode `switch`；`find_change_fields` 等预扫描）
   - 文件结构与流程：[../shared/thirdparty/ReDIVA/src/KKdLib/dsc.hpp](../shared/thirdparty/ReDIVA/src/KKdLib/dsc.hpp)、[../shared/docs/rediva_deepwiki/local/2.2_dsc_script_system.md](../shared/docs/rediva_deepwiki/local/2.2_dsc_script_system.md)、[2.1_pv_playback_system.md](../shared/docs/rediva_deepwiki/local/2.1_pv_playback_system.md)
3. **跨项目共用总索引与规范**：
   - [../shared/INDEX.md](../shared/INDEX.md)
   - [../shared/docs/REVERSE_ENGINEERING_INDEX.md](../shared/docs/REVERSE_ENGINEERING_INDEX.md)（地址与偏移事实源：[../DivaInGameSearch/src/native_layout.h](../DivaInGameSearch/src/native_layout.h)）
   - UI 风格与 DX11/HDR 宿主：[../shared/docs/UI_DESIGN_AND_FRAMEWORK.md](../shared/docs/UI_DESIGN_AND_FRAMEWORK.md)
   - 实机自测与截图：[../shared/docs/AGENT_SELF_TEST_AND_AUTOMATION.md](../shared/docs/AGENT_SELF_TEST_AND_AUTOMATION.md)
   - 多语言与构建：[../shared/docs/I18N_AND_BUILD_CONVENTIONS.md](../shared/docs/I18N_AND_BUILD_CONVENTIONS.md)
   - 已解包游戏资产（`.dsc`、`pv_db.txt`，只读）：[../shared/docs/EXTRACTED_ASSETS_INDEX.md](../shared/docs/EXTRACTED_ASSETS_INDEX.md)

## 2. 本项目专属工程原则与范围边界

- **预览器为唯一硬目标**：多轨 Clip 可视化 + 指令参数检视 + 游戏播放头同步。编辑器、游戏内 DSC 热重载均不做（方案书第 7 节仅留备忘）。
- **分层**：`dsc_core`（纯 C++，不依赖游戏与 ImGui，可单测）→ `timeline_ui`（ImGui 组件，游戏内与 Preview 共用）→ `game_bridge`（只读游戏状态）。opcode → 轨道的归类写成一张映射表。
- **DSC 定义只认 ReDIVA**：ReDIVA 执行器中为空分支的 14 个 opcode（`EFFECT`、`SET_CAMERA`、`FOG` 等）与未处理的 `PSE`（清单见方案书 6.1）语义未确认前，只显示原始参数，不编造含义。`DivaPVResearch` 暂不作为参考。
- **不妨碍游戏**：默认紧凑高度、可一键隐藏；播放中不拦截键盘 / 手柄，鼠标点击穿透；暂停后才接管鼠标。
- **帧回调零 I/O**：DSC 解析与归约只在歌曲加载时做一次；优先读取游戏内存中已加载的 DSC 缓冲区，必须读文件时放后台线程。

- **构建与自测**：`pwsh -NoProfile -File scripts/build.ps1`（构建 + CTest，含全量 `.dsc` 解析）；离线截图用 `DivaDSCTimelinePreview.exe --smoke`，用法见 [README.md](README.md)。部署遵循父目录 [../AGENTS.md](../AGENTS.md)：构建并通过单测后**实时复检** `DivaMegaMix.exe`，未运行则直接执行部署脚本，运行中跳过且不强杀。
- **opcode 表只能重新生成**：`src/dsc_core/ft_opcodes.inc` 由 `python tools/gen_opcode_table.py ../shared/thirdparty/ReDIVA src/dsc_core/ft_opcodes.inc` 生成，不手改。

## 3. 通用红线

- 未经用户明确要求，禁止修改或自增版本号。
- 玩家可见文案写入 `locales/*.toml`（仅支持 `zh-CN`、`en`、`ja`），不在代码硬编码；开发者诊断日志保持中文。
- 游戏内帧回调不得阻塞等待，不在 `DllMain` 中初始化业务；保留其他 Mod 的输入与函数 hook 链。
- ReDIVA 为街机版参考，PC 1.03 的 RVA、结构体偏移与枚举数值必须经 `DivaMegaMix.exe`（`SizeOfImage=602353664`）实机 / 反汇编核对；注意 MSVC LTCG 易失寄存器保护。
- 自动单测、离屏 WARP 预览、静态反汇编不能冒充实际游戏通过；实机验收须保留游戏画面与 Timeline 播放头同步的截图并开图核对。
- 键盘/界面自动化统一使用 AutoHotkey v2，逐步断言、失败即停；不得强杀游戏、自动演奏或未授权改写存档/其他 Mod/加载顺序。
- 禁止修改 `../shared/thirdparty/ReDIVA`、已提取 CPK/FARC 资产树及 `../DivaInGameSearch` 等只读事实源。
