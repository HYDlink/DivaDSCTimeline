#pragma once
// DivaDSCTimeline 游戏内插件设置：settings.ini 解析与热键（纯逻辑，可离线单测）。
#include "timeline_ui/timeline_view.h"
#include <string>
#include <vector>

namespace dsct {

// 热键：主键虚拟键码 + 精确修饰键组合；vk 为 0 表示禁用。
struct Hotkey { int vk=0; bool ctrl=false,shift=false,alt=false; };

struct ModSettings {
    bool enabled=true;
    std::string theme="pearl";
    TimelineSettings timeline;       // 初始高度、停靠、缩放、播放头模式、玩法轨、不透明度
    float uiScale=0.0f;              // 0 为按 1080p 自动
    std::string uiColorOutput="auto";// auto / sdr / hdr10 / scrgb（同 DivaInGameSearch）
    float uiWhiteNits=0.0f;          // HDR 界面白亮度，0 为跟随 Luma
    bool hideWhenNotPaused=false;    // 仅暂停时显示
    bool suppressPvSeekOverlay=false;// 与 DivaPVSeek 联动时是否隐藏其自带进度条与提示条（默认 0 保留）
    Hotkey cycleHeight{'T',true,false,false};         // Ctrl+T
    Hotkey zoomIn{0x21,true,false,false};             // Ctrl+PageUp
    Hotkey zoomOut{0x22,true,false,false};            // Ctrl+PageDown
    Hotkey toggleSide{'T',true,true,false};           // Ctrl+Shift+T
    Hotkey togglePlayhead{'P',true,true,false};       // Ctrl+Shift+P
    Hotkey toggleGameplay{'N',true,true,false};       // Ctrl+Shift+N（避开卡拉OK Mod 的 Ctrl+G）
};

// 参数 text 为热键文本（如 "Ctrl+Shift+T"、"F7"、"none"）；失败返回 false 且不改 out。
bool ParseHotkey(const std::string& text,Hotkey& out);
// 返回热键的可读文本（如 "Ctrl+PageUp"）。
std::string HotkeyText(const Hotkey& key);
// 参数 iniText 为 settings.ini 内容；未知键与非法值写入 warnings（中文），保留默认值。
ModSettings ParseModSettings(const std::string& iniText,std::vector<std::string>& warnings);
// 将运行期可调的 TimelineSettings（height/side/playhead/zoom/gameplay_lane）写回 settings.ini 文本，保留注释与其余配置。
std::string UpdateTimelineSettingsIni(const std::string& iniText,const TimelineSettings& timeline);

}
