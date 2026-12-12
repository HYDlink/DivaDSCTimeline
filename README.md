# DivaDSCTimeline

[English](README.en.md) · 简体中文

《初音未来 Project DIVA Mega Mix+》（PC 1.03）DivaModLoader 插件：在 PV 播放时于画面上方或底部实时显示多轨 DSC 时间轴（场景、镜头、角色动作、表情、特效等）。

[演示视频](https://www.bilibili.com/video/BV1KpCuzhECN/?t=52.7)

![DivaDSCTimeline 实时多轨时间轴与指令详情实机截图](docs/images/timeline-preview.jpg)

## 安装方法

1. 在 [Releases](https://github.com/HYDlink/DivaDSCTimeline/releases) 下载最新 `DivaDSCTimeline-v*.zip`。
2. 解压得到 `DivaDSCTimeline` 文件夹，放入游戏根目录的 `mods/` 下（确保路径为 `mods/DivaDSCTimeline/DivaDSCTimeline.dll`）。
3. 在 DivaModLoader 管理器（或 `config.toml`）中启用 `DivaDSCTimeline`。

## 使用方式

进入任意 PV 后，时间轴会自动出现在画面下方并与播放进度同步（只读游戏状态，不影响存档与成绩）。

| 快捷键（默认） | 功能 |
| --- | --- |
| `Ctrl + T` | 切换高度：紧凑 → 展开 → 隐藏 |
| `Ctrl + PageUp` / `PageDown` | 放大 / 缩小时间刻度 |
| `Ctrl + Shift + T` | 切换停靠位置：底部 / 顶部 |
| `Ctrl + Shift + P` | 切换播放头模式：翻页 / 滚动 |
| `Ctrl + Shift + G` | 在展开模式下显示 / 隐藏玩法轨 |

### 暂停时查看详情
- 播放中不拦截鼠标输入；**暂停后** 可直接用鼠标点选时间轴上的片段查看指令详情、滚轮缩放或拖动平移。
- 如果同时安装了 **DivaPVSeek**，在时间轴上还可联动跳转。

## 常见设置（`settings.ini`）

配置文件位于 `mods/DivaDSCTimeline/settings.ini`，可用记事本修改默认快捷键、默认显示模式、停靠位置、语言（`auto` / `zh-CN` / `en` / `ja`）与主题（`pearl` / `classic`）。

## 反馈问题

如遇异常，请附上 `mods/DivaDSCTimeline/DivaDSCTimeline.log`。
