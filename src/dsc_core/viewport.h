#pragma once
// Timeline 视窗计算：翻页 / 连续滚动两种播放头模式与节拍网格。纯计算，不依赖 ImGui，可单测。
#include "dsc_timeline.h"
#include <functional>
#include <limits>

namespace dsct {

enum class PlayheadMode { Page, Scroll };

// 缩放档位：有节拍信息时为每页小节数，否则为每页秒数。
inline constexpr int kZoomLevels=5;
inline constexpr int kZoomBars[kZoomLevels]={1,2,4,8,16};
inline constexpr int kZoomSeconds[kZoomLevels]={2,4,8,16,32};
inline constexpr int kDefaultZoom=2;

// 翻页参数：播放头到达页宽 90% 时翻页，新页保留上一页末尾约 10%。
inline constexpr double kFlipAt=0.9;
inline constexpr double kOverlap=0.1;
// 连续滚动模式下播放头固定在页宽 30% 处。
inline constexpr double kScrollAnchor=0.3;

struct ViewWindow {
    double startMs=0,lengthMs=8000;
    double EndMs() const { return startMs+lengthMs; }
    bool Contains(double t) const { return t>=startMs && t<EndMs(); }
};

// 参数 timeline/atMs/zoom 为时间线、取节拍的时刻与缩放档位；返回页长（毫秒）。
double PageLengthMs(const Timeline& timeline,double atMs,int zoom);
// 参数 timeline/t 为时间线与时刻；返回不晚于 t 的最近小节线 / 拍线 / 整秒。没有节拍信息时前两者退回整秒。
double FloorBar(const Timeline& timeline,double t);
double FloorBeat(const Timeline& timeline,double t);

// 参数 timeline/t/lengthMs/minStartMs 为时间线、播放头、页长与新页起点下限（不含）；
// 依次尝试对齐小节线、拍线、不对齐，返回满足“起点不晚于播放头、播放头未到翻页点、起点晚于下限”的新页起点。
double ChoosePageStart(const Timeline& timeline,double t,double lengthMs,double minStartMs=-std::numeric_limits<double>::infinity());

// 维护当前页；每帧以播放头调用 Update。
class PageController {
public:
    // 参数 timeline/playheadMs/zoom/mode/customLengthMs 为时间线、播放头、缩放档位、播放头模式与可选自定义页宽（>0 时覆盖档位）。
    ViewWindow Update(const Timeline& timeline,double playheadMs,int zoom,PlayheadMode mode,double customLengthMs=0.0);
    // 下次 Update 重新选页（切歌、跳转、缩放后调用）。
    void Reset() { valid=false; }
    const ViewWindow& Current() const { return current; }
    int Flips() const { return flips; }
private:
    ViewWindow current;
    bool valid=false;
    int zoomUsed=-1;
    double customLengthUsed=0.0;
    PlayheadMode modeUsed=PlayheadMode::Page;
    int flips=0;
};

// 参数 timeline/view/visit 为时间线、视窗与回调；按时间顺序回调视窗内的每条拍线（isBar 表示小节线，bar 为从 1 开始的小节号）。
// 没有节拍信息时按整秒回调，isBar 为每 5 秒一次，bar 为秒数。
void ForEachGridLine(const Timeline& timeline,const ViewWindow& view,const std::function<void(double t,bool isBar,int bar)>& visit);

}
