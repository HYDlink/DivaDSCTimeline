#pragma once
// 游戏内与离线预览共用的 ImGui Timeline 组件。只接收时间线、播放头与暂停状态，不关心数据来源。
#include "dsc_core/viewport.h"
#include <imgui.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace dsct {

enum class HeightMode { Hidden, Compact, Expanded };
enum class DockSide { Bottom, Top };

struct SeekAnchor {
    double timeMs=0;
    int kind=0;                  // 0=START, 1=MOTION, 2=CHANGE_FIELD（与 PvSeekAnchorKind 一致）
};

struct SeekOverlayInput {
    bool available=false;
    bool busy=false;
    bool freeSeek=false;
    double selectedMs=-1.0;      // 暂停选点目标（毫秒），无为 -1
    const std::vector<SeekAnchor>* anchors=nullptr;
};

struct HotkeyLabels {
    std::string cycleHeight;
    std::string zoomIn;
    std::string zoomOut;
    std::string toggleSide;
    std::string togglePlayhead;
    std::string toggleGameplay;
};

struct TimelineSettings {
    HeightMode height=HeightMode::Compact;
    DockSide side=DockSide::Bottom;
    float opacity=0.88f;
    PlayheadMode playhead=PlayheadMode::Page;
    int zoom=kDefaultZoom;
    bool showGameplay=false;     // 展开档是否显示玩法轨（音符等），默认隐藏以免遮挡演出视角
};

struct TimelineFrameInput {
    double playheadMs=0;
    bool paused=false;
    float uiScale=1.0f;          // 以 1080p 为 1.0
    ImFont* labelFont=nullptr;   // 轨道与片段上的小字号字体；空则用当前字体
    const char* title=nullptr;   // 标题（如 DSC 文件名），可空
    HotkeyLabels hotkeys;        // 当前生效快捷键文本，供界面提示展示
    SeekOverlayInput seek;       // DivaPVSeek 联动状态（未安装时 available=false）
    const std::unordered_map<int,std::string>* lyrics=nullptr; // 当前 PV 歌词表（lyric_index -> UTF-8 文本），可空
    bool forcePullTab=false;     // 强制展示隐藏态边缘拉出把手（供离线截图验证）
    bool forceHoverTooltip=false;// 强制展示当前选中片段的悬停参数提示（供离线截图验证）
};

struct TimelineFrameOutput {
    float occupiedHeight=0;      // 本帧占用的屏幕高度（像素）
    bool wantsMouse=false;       // 鼠标位于可交互控件或暂停态 Timeline 上；宿主据此决定是否拦截鼠标
    bool hasSeekRequest=false;   // 用户点击标尺/缩略条/双击片段发起了跳转请求
    double seekTargetMs=0;       // 跳转目标时间（毫秒）
    bool seekExact=false;        // 是否请求精确跳转（按住 Shift 且 freeSeek 开启）
};

class TimelineView {
public:
    // 参数 timeline 为新时间线；清除选中并重新选页。
    void SetTimeline(std::shared_ptr<const Timeline> timeline);
    const std::shared_ptr<const Timeline>& GetTimeline() const { return timeline; }
    // 在 ImGui 帧内调用；按主视口尺寸停靠在屏幕上边或下边。
    TimelineFrameOutput Draw(const TimelineFrameInput& input);

    void CycleHeight();
    void Hide();
    void Show();
    void ToggleCharaExpanded();
    void SetCharaExpanded(bool value) { charaExpanded=value; laneScroll=0; }
    bool CharaExpanded() const { return charaExpanded; }
    void ToggleOtherExpanded();
    void SetOtherExpanded(bool value) { otherExpanded=value; laneScroll=0; }
    bool OtherExpanded() const { return otherExpanded; }
    void ZoomIn();
    void ZoomOut();
    void TogglePlayheadMode();
    void ToggleSide();
    void ToggleGameplay() { settings.showGameplay=!settings.showGameplay; laneScroll=0; }
    // 跳转后调用，使下一帧按新播放头重新选页。
    void OnSeek();
    // 参数 clip 为 Timeline::clips 下标，-1 取消选中。
    void Select(int clip) { selected=clip; }
    int Selected() const { return selected; }
    const ViewWindow& View() const { return view; }
    bool FreeView() const { return freeView; }
    int PageFlips() const { return pages.Flips(); }

    TimelineSettings settings;

private:
    std::shared_ptr<const Timeline> timeline;
    PageController pages;
    ViewWindow view;
    ViewWindow freeWindow;
    HeightMode lastVisibleHeight=HeightMode::Compact;
    bool charaExpanded=false;
    bool otherExpanded=false;
    bool pullTabVisible=false;
    bool freeView=false;
    bool wasPaused=false;
    bool dragging=false;
    bool draggingOverview=false;
    bool draggingScroll=false;
    float scrollDragOffsetY=0;
    double dragStartMs=0;
    double customZoomMs=0;       // 滚轮自由缩放后的持久化页宽（>0 时在恢复播放与跳转后仍保留）
    float laneScroll=0;
    int selected=-1;

    TimelineFrameOutput DrawPullTab(const TimelineFrameInput& input);
    void DrawDetails(const TimelineFrameInput& input,float timelineTop,float timelineBottom);
};

}
