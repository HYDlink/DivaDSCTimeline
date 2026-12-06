# DivaDSCTimeline 现状与交接（2026-12-06）

> 新对话先读本文件，再读 [../AGENTS.md](../AGENTS.md) 与 [../README.md](../README.md)。方案书：[../../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md](../../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md)。

## 1. 一句话现状

游戏内插件 `DivaDSCTimeline.dll` 已写完并**已部署**到游戏 `mods\DivaDSCTimeline`，**尚未实机验收**；下一步是用户启动游戏测试，Agent 根据 `DivaDSCTimeline.log` 修正。

## 2. 进度

| 阶段 | 状态 | 证据 |
| --- | --- | --- |
| Phase 1：`dsc_core` + Timeline 组件 + 离线预览 | 完成 | 349 个 `.dsc` 全量解析到 END；11 组 WARP 截图逐张开图核对（`artifacts/smoke/20261206-004844`） |
| Phase 2：游戏内悬浮层（DML 插件，只读内存） | 代码完成、已部署、**未实机验证** | 干净重建零警告；CTest 5/5；部署记录 `artifacts/deployment/20261206-095046` |
| Phase 3：场景名 / 动作名 / 歌词文本（读 `pv_db`） | 未开始 | — |

CTest 5 项：合成数据、全量解析、插件设置解析、插件非游戏宿主加载（构建身份不符自动停用）、文案硬编码检查。

## 3. 已定决策（勿重议）

- 不做网页前端、WebSocket、本地 IPC：预览器与游戏同进程（ImGui 悬浮层），另编译离线 `DivaDSCTimelinePreview.exe`。
- 界面占屏要小：紧凑（默认）/ 展开 / 隐藏三档；有缩放；**翻页模式**（固定时长页，播放头走到 90% 翻到下一页，重叠 10%，页起点对齐小节线，太短退回拍线）。
- 播放中不拦截任何输入；只有原生暂停且鼠标在 Timeline 上时才接管鼠标。
- 不做音频波形；不做 DSC 编辑器（真要做将来走网页，方案书第 7 节备忘）。
- DSC 定义只认 ReDIVA；`DivaPVResearch` 暂不参考。语义未确认：14 个空分支 + `PSE`，只显示原始参数。
- 不改版本号；部署须用户授权且游戏已关闭；不强杀游戏。

## 4. 插件工作方式

- 入口 `src/mod/mod.cpp`：DML 导出 `Init / PostInit / D3DInit / OnFrame / OnResize`。
  - `Init`：读 `settings.ini`、语言、开日志（后台线程写盘）、建 ImGui 上下文。
  - `PostInit`：核对宿主构建（`TimeDateStamp=1666920875`、`SizeOfImage=602353664`），不符则全程不读原生地址；把原生 DSC 定义表 `0xDAC350` 与 ReDIVA 表逐项比对并写日志。
  - `D3DInit`：初始化 ImGui Win32/DX11 后端，并在此建字体（避免进 PV 首帧卡顿）。
  - `OnFrame`：读状态 → 每 30 帧快照 DSC 缓冲比哈希（连续两次一致才在后台线程解析）→ 轮询热键 → 绘制。首个可见帧安装窗口消息链头（保留原链），只在暂停且鼠标在 Timeline 上时吞鼠标消息。
- HDR：复用 DivaInGameSearch 的 `ui_color_output` / `ui_color_profile`（检测到 Luma 自动走 HDR 合成；`ui_color_output = sdr` 可回退）。
- 只读地址（`src/game_bridge/native_layout.h`，抄自 DivaPVSeek 静态逆向，均未实机验证）：

| 用途 | 地址 |
| --- | --- |
| `pv_game` 实例 | `0x12C2330` |
| 已加载 / DSC 执行器已初始化 | `pv_game+0x0` / `pv_game+0xC8+0x0` |
| 暂停 | `pv_game+0x2DBE9`（请求）、`+0x2DBEA`（生效） |
| 播放头（**实际使用**） | `pv_data curr_time` = `pv_game+0xC8+0x2BF40`（int64 纳秒） |
| 播放头（对照，只写日志） | `pv_game+0x2D348` |
| DSC 缓冲 | `pv_game+0xC8+0xC`，int32[45000]，首字 ≥ `0x10000000` 视为签名 |
| 格式标志 / 游戏类型 | `pv_game+0xC8+0x2C4E1`（1=FT）/ `0xDAE930` |

- 内存缓冲按原生规则解析：参数布局由格式标志决定（不是签名）；FT 且游戏类型 ≥ 5 时 `MODE_SELECT` 少一个参数（`ParseOptions::modeSelectShort`）。

## 5. 实机验收清单（用户在场时）

1. 启动游戏，看 `mods\DivaDSCTimeline\DivaDSCTimeline.log`：
   - `匹配 PC 1.03`；
   - `原生 DSC 定义表 107 项与 ReDIVA 表一致`（若不一致会列出条目，以原生为准修正 `tools/gen_opcode_table.py` 的覆盖表）；
   - `图形初始化完成`、`界面色彩：…`（HDR 路径与结果码）。
2. 进 PV 鉴赏：日志 `PV 已加载：游戏类型 N` → `DSC 已载入：… N 条指令`；画面底部出现 Timeline，播放头随音乐走、到页尾翻页。
   - 对照：同一首歌在离线预览里的指令数应一致或接近（游戏缓冲可能合并了多个 DSC）。
   - 心跳里 `pv_data 时间` 与 `pv_game 时间` 应同步增长；若 `pv_data` 不动而 `pv_game` 动，改用后者。
3. 原生暂停：日志 `原生暂停`；鼠标在 Timeline 上可点选、滚轮缩放、拖动，点击不传给游戏；恢复后回到播放头所在页。
4. 热键 `Ctrl+T / Ctrl+PageUp / Ctrl+PageDown / Ctrl+Shift+T / Ctrl+Shift+P / Ctrl+Shift+N`（`toggle_gameplay` 已避开卡拉 OK Mod 的 `Ctrl+G`）。
5. 退出到菜单：日志 `PV 未加载`，Timeline 消失；换一首歌应重新载入。
6. 普通打歌也看一遍（不影响判定；必要时 `only_when_paused = 1`）。
7. 截图须同时有游戏画面与 Timeline，开图核对后才算通过；结论写回本文件第 2 节。

## 6. 已知风险 / 待确认

- 上述地址全部未实机验证；时间线不出现或时间不对，先看日志判断是哪一项读错。
- 游戏可能隐藏鼠标指针，暂停时无法点选（可考虑暂停时 `io.MouseDrawCursor`）。
- 底部 Timeline 可能与 DivaKaraoke 歌词重叠（`Ctrl+Shift+T` 移到顶部）。
- 热键不拦截，游戏仍能收到 `Ctrl+T` 等按键（选的都是游戏不用的组合）。
- 游戏内标题只显示固定的“DSC 时间轴”，未取 PV 编号 / 歌名。
- 停用：`mods\DivaDSCTimeline\config.toml` 改 `enabled = false`；回滚：用部署记录里的 `config.toml.before`。

## 7. 下一步

1. 按第 5 节实机验收，按日志修正地址 / 行为。
2. Phase 3：读 `pv_db` 显示场景名、动作名、歌词文本；标题显示 PV 名。
3. 补全高频未确认 opcode 语义（`EFFECT` 2822、`EFFECT_OFF` 430、`FACE_TYPE` 341、`LIGHT_ROT` 149、`TARGET_FLAG` 20）——须对照 PC 1.03 反汇编。

## 8. 工作流要点（踩过的坑）

- 通过 SSH 反向隧道操作 Windows；脚本一律 `pwsh -NoProfile -File`（UTF-8 无 BOM，PowerShell 5.1 会读错）；远端默认 `cmd`，复杂命令写成 `.ps1` 上传后执行。
- 构建：`pwsh -NoProfile -File scripts/build.ps1`（产物 `artifacts/release/DivaDSCTimeline`）。`VSLANG` 必须是 `1033`：中文编译器输出会让 CMake/NMake 漏掉头文件依赖，改头文件后不重编，残留旧目标文件可能导致崩溃。改了头文件不放心就删 `build/release` 全量重建。
- 部署：游戏关闭时 `pwsh -NoProfile -File scripts/deploy.ps1 -GameDirectory 'E:\SteamLibrary\steamapps\common\Hatsune Miku Project DIVA Mega Mix Plus'`（保留已有 `settings.ini`，自动备份）。
- SSH 是会话 0，Agent 不能启动游戏；离线截图（WARP）可以：`DivaDSCTimelinePreview.exe --smoke …`，用法见 README。
- 删除文件不用通配符批量删；新输出放新的时间戳目录。
- `src/dsc_core/ft_opcodes.inc` 只能用 `tools/gen_opcode_table.py` 从 ReDIVA 重新生成。
