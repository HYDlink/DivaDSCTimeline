#pragma once
// 把扁平 DSC 指令流归约为多轨 Clip（区间与关键帧）和节拍网格。只读，保留到原始事件的引用。
#include "dsc_format.h"
#include <memory>
#include <string>
#include <vector>

namespace dsct {

inline constexpr int kMaxCharas=6;

// 指令归属的大类；决定进入哪条轨道。
enum class Category { Hidden, Field, Camera, CharaMotion, CharaFace, CharaMouth, CharaBody, Effect, PostFx, Lyric, Control, Gameplay, Other };

// 参数 opcode 为指令编号；返回归类（映射表集中在 dsc_timeline.cpp）。
Category OpcodeCategory(int opcode);

// 轨道上的一个元素：区间（endMs>startMs）或关键帧（instant）。
struct Clip {
    double startMs=0,endMs=0;
    int eventIndex=0;    // DscScript::events 下标
    int opcode=0;
    int value=0;         // 主值：场景序号、镜头序号、动作序号、歌词序号等
    int chara=-1;        // 角色序号 0–5，非角色指令为 -1
    int branch=0;        // 0 全局，1 失败，2 成功
    bool instant=true;
};

// 轨道种类；界面按种类取名称与配色。
enum class LaneKind { Field, Camera, Chara, CharaMotion, CharaFace, CharaMouth, CharaBody, Effect, PostFx, Fx, Lyric, Control, Gameplay, Other };

// 一条显示轨道：引用 Timeline::clips 的下标，按起点升序。
struct Lane {
    LaneKind kind=LaneKind::Other;
    int chara=-1;              // 角色分轨的角色序号
    std::vector<int> clips;
    double maxSpanMs=0;        // 本轨最长区间，用于可见范围检索
};

struct BeatSegment { double startMs; double bpm; int beatsPerBar; };

struct Timeline {
    std::shared_ptr<const DscScript> script;
    std::vector<Clip> clips;
    std::vector<Lane> compactLanes;   // 紧凑档：场景 / 镜头 / 角色合并 / 其他合并
    std::vector<Lane> charaSubLanes;  // 角色分轨：按角色拆分为动作 / 表情 / 嘴型 / 身体（仅含非空轨）
    std::vector<Lane> otherSubLanes;  // 其他分轨：特效 / 后处理 / 歌词 / 流程控制 / 未分类 / 玩法音符
    std::vector<Lane> expandedLanes;  // 展开档：全部轨道，角色按人分动作 / 表情 / 嘴型 / 身体
    std::vector<BeatSegment> beats;   // BAR_TIME_SET 分段，可能为空
    double durationMs=0;
    int fieldChanges=0;
    int unconfirmedEvents=0;          // 语义未经 ReDIVA 确认的事件数（空分支 / 未处理）

    // 参数 t 为毫秒；返回该处节拍分段，没有节拍信息时返回 nullptr。
    const BeatSegment* BeatAt(double t) const;
};

// 参数 script 为解析结果；返回归约后的时间线。
std::shared_ptr<const Timeline> BuildTimeline(std::shared_ptr<const DscScript> script);

// 参数 timeline 为时间线；返回 JSON 文本（事件、区间与轨道），供调试或日后编辑器使用。
std::string ExportTimelineJson(const Timeline& timeline);

}
