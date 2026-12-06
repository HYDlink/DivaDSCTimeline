# DivaDSCTimeline

《初音未来 Project DIVA Mega Mix+》（PC 1.03）DSC 多轨 Timeline 预览器。方案书：[../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md](../shared/docs/proposals/03_DSC_TIMELINE_VIEWER.md)。

## 当前进度

| 阶段 | 状态 |
| --- | --- |
| Phase 1：离线跑通（`dsc_core` + Timeline 组件 + `DivaDSCTimelinePreview.exe`） | **已完成**，自动验收与离屏截图通过（不代表实机通过） |
| Phase 2：游戏内播放头同步（DML 插件） | **代码完成、已部署，尚未实机验收**（见 [docs/STATUS.md](docs/STATUS.md)） |
| Phase 3：游戏内解析任意 PV | 未开始 |

## 目录

| 路径 | 内容 |
| --- | --- |
| `src/dsc_core/` | 纯 C++：FT DSC 解析（`dsc_format`）、多轨归约与 JSON 导出（`dsc_timeline`）、翻页 / 滚动视窗与节拍网格（`viewport`）。不依赖游戏与 ImGui |
| `src/dsc_core/ft_opcodes.inc` | 由 `tools/gen_opcode_table.py` 从 ReDIVA 源码生成的 107 个 FT opcode 表（名称、参数个数、参数语义、语义状态），**勿手改** |
| `src/timeline_ui/` | 游戏内与预览共用的 ImGui 组件（`TimelineView`）与字体加载 |
| `src/preview/` | 离线预览程序 |
| `src/game_bridge/` | 只读游戏状态：构建身份核对、播放头 / 暂停 / DSC 缓冲快照（地址见 `native_layout.h`） |
| `src/mod/` | DML 插件入口与悬浮层宿主（`mod.cpp`）、`settings.ini` 解析 |
| `src/ui_color_output.*`、`src/ui_color_profile.*` | 复用自 `DivaInGameSearch` 的 Luma / HDR 合成 |
| `src/i18n.*`、`src/ui_theme.*`、`tools/i18n_gen.cpp` | 复用自 `DivaInGameSearch`（多语言管线、Pearl / Classic 主题） |
| `locales/` | 玩家可见文案（`zh-CN` / `en` / `ja`） |
| `tests/dsc_core_tests.cpp` | 自动验收：opcode 表、合成数据解析与归约、翻页不变量、整目录 `.dsc` 全量解析 |

## 构建与验收

```powershell
pwsh -NoProfile -File scripts/build.ps1
```

需用 PowerShell 7（`pwsh`）运行；脚本为无 BOM 的 UTF-8，Windows PowerShell 5.1 会读错中文。
CTest 包含：合成数据验收、全量解析验收（`F:/DivaKaraOkeLyrics/main-extract/rom/script` 存在时，可用 `-DDSC_CORPUS_DIR=` 改目录）、文案硬编码检查。

2026-12-06 结果：`main-extract/rom/script` 下 349 个 `.dsc` 全部完整解析到 `END`、无剩余字节（共 930,845 条指令，112 个文件含 `BAR_TIME_SET`）；干净重建零警告。

## 游戏内插件

部署（游戏须已关闭）：

```powershell
pwsh -NoProfile -File scripts/deploy.ps1 -GameDirectory '<游戏目录>'
```

进入 PV 后画面底部显示时间线，与 PV 播放头同步。只读游戏内存，不安装函数 Hook。

| 热键（`settings.ini` 可改） | 作用 |
| --- | --- |
| `Ctrl+T` | 高度：紧凑 → 展开 → 隐藏 |
| `Ctrl+PageUp` / `Ctrl+PageDown` | 放大 / 缩小 |
| `Ctrl+Shift+T` | 停靠：下 / 上 |
| `Ctrl+Shift+P` | 播放头模式：翻页 / 滚动 |
| `Ctrl+Shift+G` | 展开档显示 / 隐藏玩法轨 |

原生暂停后可用鼠标点选片段、滚轮缩放、拖动平移；播放中不拦截任何输入。诊断日志：`mods\DivaDSCTimeline\DivaDSCTimeline.log`（中文）。

## 离线预览

```powershell
build/release/DivaDSCTimelinePreview.exe --dsc F:/DivaKaraOkeLyrics/main-extract/rom/script/pv_045_hard.dsc
```

| 快捷键（仅预览） | 作用 |
| --- | --- |
| 空格 | 播放 / 暂停 |
| ← / → | 跳转 ±5 秒 |
| H | 高度：紧凑 → 展开 → 隐藏 |
| + / - | 缩放（1 / 2 / 4 / 8 / 16 小节；无节拍信息时 2~32 秒） |
| M | 播放头模式：翻页 / 滚动 |
| T | 停靠：下 / 上 |
| G | 展开档显示 / 隐藏玩法轨 |

暂停后可点选片段查看详情、滚轮缩放、拖动平移；恢复播放自动回到播放头所在页。

自动截图（WARP 离屏，SSH 会话中可用），截图旁生成同名 `.log` 诊断：

```powershell
DivaDSCTimelinePreview.exe --smoke --dsc <文件> --output artifacts/x.png [--time 毫秒] [--play 毫秒] [--paused]
  [--mode compact|expanded|hidden] [--side bottom|top] [--playhead page|scroll] [--zoom 0-4] [--gameplay]
  [--select-opcode 名称 | --select-event 序号] [--language zh-CN|en|ja|qps] [--theme pearl|classic] [--size 宽x高]
DivaDSCTimelinePreview.exe --dsc <文件> --json <输出.json>   # 只导出时间线 JSON
```

## 已知限制

- 参数语义只来自 ReDIVA 执行器（街机版），未对 PC 1.03 逐条核对；14 个空分支 opcode 与 `PSE` 只显示原始参数。全量样本中实际出现的未确认 opcode：`EFFECT`（2822 次）、`FACE_TYPE`（341）、`EFFECT_OFF`（430）、`LIGHT_ROT`（149）、`TARGET_FLAG`（20）。
- 节拍网格以 `BAR_TIME_SET` 所在时刻为第一小节起点；多数官方谱面只有一条，无节拍信息时按秒。
- 场景名、动作名、歌词文本需要 `pv_db`，Phase 3 接入；目前片段上只显示序号。
