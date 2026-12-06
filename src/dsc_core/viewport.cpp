#include "viewport.h"
#include <algorithm>
#include <cmath>

namespace dsct {
namespace {
double BeatMs(const BeatSegment& s) { return 60000.0/s.bpm; }
double BarMs(const BeatSegment& s) { return BeatMs(s)*s.beatsPerBar; }
// 参数 timeline/t/unit 为时间线、时刻与单位函数；返回所在节拍分段内不晚于 t 的网格线。
double FloorGrid(const Timeline& timeline,double t,double (*unit)(const BeatSegment&)) {
    const auto* seg=timeline.BeatAt(t);
    if(!seg) return std::floor(t/1000.0)*1000.0;
    const double u=unit(*seg);
    return seg->startMs+std::floor((t-seg->startMs)/u)*u;
}
}

double PageLengthMs(const Timeline& timeline,double atMs,int zoom) {
    zoom=std::clamp(zoom,0,kZoomLevels-1);
    if(const auto* seg=timeline.BeatAt(atMs)) return BarMs(*seg)*kZoomBars[zoom];
    return kZoomSeconds[zoom]*1000.0;
}

double FloorBar(const Timeline& timeline,double t) { return FloorGrid(timeline,t,BarMs); }
double FloorBeat(const Timeline& timeline,double t) { return FloorGrid(timeline,t,BeatMs); }

double ChoosePageStart(const Timeline& timeline,double t,double lengthMs,double minStartMs) {
    double target=t-kOverlap*lengthMs;
    // 歌曲开头不显示负时间：播放头已过 0 时，页起点不早于 0。
    if(target<0 && t>=0) target=0;
    const double candidates[]={FloorBar(timeline,target),FloorBeat(timeline,target),target};
    for(double c:candidates) {
        if(c<0 && t>=0) continue;
        if(c>minStartMs && c<=t && t<c+kFlipAt*lengthMs) return c;
    }
    return target;
}

ViewWindow PageController::Update(const Timeline& timeline,double t,int zoom,PlayheadMode mode,double customLengthMs) {
    const double targetLen=customLengthMs>0.0?customLengthMs:PageLengthMs(timeline,t,zoom);
    if(mode==PlayheadMode::Scroll) {
        current.lengthMs=targetLen;
        current.startMs=t-kScrollAnchor*current.lengthMs;
        valid=false;zoomUsed=zoom;customLengthUsed=customLengthMs;modeUsed=mode;
        return current;
    }
    const bool reset=!valid || zoom!=zoomUsed || std::fabs(customLengthMs-customLengthUsed)>1.0 || modeUsed!=mode;
    if(reset || t<current.startMs || t>=current.EndMs()) {
        // 首次、缩放或跳转：重新选页，不计为翻页。
        current.lengthMs=targetLen;
        current.startMs=ChoosePageStart(timeline,t,current.lengthMs);
    } else if(t>=current.startMs+kFlipAt*current.lengthMs) {
        current.startMs=ChoosePageStart(timeline,t,targetLen,current.startMs);
        current.lengthMs=targetLen;
        ++flips;
    }
    valid=true;zoomUsed=zoom;customLengthUsed=customLengthMs;modeUsed=mode;
    return current;
}

void ForEachGridLine(const Timeline& timeline,const ViewWindow& view,const std::function<void(double,bool,int)>& visit) {
    if(timeline.beats.empty()) {
        for(double s=std::ceil(view.startMs/1000.0);s*1000.0<view.EndMs();s+=1.0) visit(s*1000.0,std::fmod(s,5.0)==0.0,int(s));
        return;
    }
    int barBase=0; // 当前分段第一小节之前的累计小节数
    for(size_t i=0;i<timeline.beats.size();++i) {
        const auto& seg=timeline.beats[i];
        const double segEnd=i+1<timeline.beats.size()?timeline.beats[i+1].startMs:std::numeric_limits<double>::infinity();
        const double beat=BeatMs(seg);
        // 第一个分段向前延伸，覆盖 BAR_TIME_SET 之前的片段。
        const double segStart=i==0?-std::numeric_limits<double>::infinity():seg.startMs;
        const double from=std::max(segStart,view.startMs),to=std::min(segEnd,view.EndMs());
        if(from<to) {
            long long k=static_cast<long long>(std::ceil((from-seg.startMs)/beat-1e-9));
            for(double t=seg.startMs+k*beat;t<to;t=seg.startMs+(++k)*beat) {
                const bool isBar=((k%seg.beatsPerBar)+seg.beatsPerBar)%seg.beatsPerBar==0;
                const long long barInSeg=static_cast<long long>(std::floor(double(k)/seg.beatsPerBar));
                visit(t,isBar,barBase+static_cast<int>(barInSeg)+1);
            }
        }
        if(std::isfinite(segEnd)) barBase+=static_cast<int>(std::ceil((segEnd-seg.startMs)/BarMs(seg)-1e-9));
    }
}

}
