#pragma once
#include <imgui.h>

namespace dsct {

struct TimelineFonts {
    ImFont* text=nullptr;   // 详情面板正文
    ImFont* label=nullptr;  // 轨道名与片段标签
};

// 按分辨率计算 Timeline 专用温和非线性缩放倍率（1080p=1.0，2K≈1.25，4K≈1.70，小窗下限 0.85）；
// 若 configuredScale > 0 则直接使用手动配置值。
float ResolveTimelineUiScale(float configuredScale,float width,float height);

// 参数 scale 为界面倍率（1080p 为 1.0）；按共享 UI 规范从 %WINDIR%\Fonts 选字体（简中优先雅黑，其余优先日文字体并合入雅黑）。
// 字形只收录基本拉丁、常用符号与当前语言全部文案，图集很小。须在 ImGui 上下文创建后、后端建图集前调用。
TimelineFonts SetupTimelineFonts(float scale);

}
