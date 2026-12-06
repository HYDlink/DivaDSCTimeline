#include "dsc_timeline.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <sstream>
#include <string_view>

namespace dsct {
namespace {

// opcode → 大类映射表；未列出的归入 Other。依据 ReDIVA 执行器中各指令的作用对象。
Category CategoryOf(std::string_view name) {
    static const std::map<std::string_view,Category> table={
        {"END",Category::Hidden},{"TIME",Category::Hidden},
        {"CHANGE_FIELD",Category::Field},{"FADEIN_FIELD",Category::Field},{"FADEOUT_FIELD",Category::Field},
        {"HIDE_FIELD",Category::Field},{"MOVE_FIELD",Category::Field},{"SCENE_ROT",Category::Field},
        {"DATA_CAMERA",Category::Camera},{"SET_CAMERA",Category::Camera},{"MOVE_CAMERA",Category::Camera},
        {"DATA_CAMERA_START",Category::Camera},{"EDIT_CAMERA",Category::Camera},{"NEAR_CLIP",Category::Camera},
        {"SET_MOTION",Category::CharaMotion},{"SET_PLAYDATA",Category::CharaMotion},{"EDIT_MOTION",Category::CharaMotion},
        {"EDIT_MOTION_LOOP",Category::CharaMotion},{"EDIT_MOTION_F",Category::CharaMotion},{"EDIT_MOT_SMOOTH_LEN",Category::CharaMotion},
        {"EYE_ANIM",Category::CharaFace},{"LOOK_ANIM",Category::CharaFace},{"EXPRESSION",Category::CharaFace},
        {"LOOK_CAMERA",Category::CharaFace},{"EDIT_FACE",Category::CharaFace},{"EDIT_EYELID",Category::CharaFace},
        {"EDIT_EYE",Category::CharaFace},{"EDIT_BLUSH",Category::CharaFace},{"EDIT_EXPRESSION",Category::CharaFace},
        {"EDIT_EYE_ANIM",Category::CharaFace},{"EDIT_EYELID_ANIM",Category::CharaFace},{"AUTO_BLINK",Category::CharaFace},
        {"FACE_TYPE",Category::CharaFace},
        {"MOUTH_ANIM",Category::CharaMouth},{"EDIT_MOUTH",Category::CharaMouth},{"EDIT_MOUTH_ANIM",Category::CharaMouth},
        {"HAND_ANIM",Category::CharaBody},{"EDIT_HAND_ANIM",Category::CharaBody},
        {"MIKU_MOVE",Category::CharaBody},{"MIKU_ROT",Category::CharaBody},{"MIKU_DISP",Category::CharaBody},
        {"MIKU_SHADOW",Category::CharaBody},{"SHADOWHEIGHT",Category::CharaBody},{"SHADOWPOS",Category::CharaBody},
        {"SET_CHARA",Category::CharaBody},{"EDIT_MOVE",Category::CharaBody},{"EDIT_SHADOW",Category::CharaBody},
        {"EDIT_ITEM",Category::CharaBody},{"EDIT_DISP",Category::CharaBody},{"AIM",Category::CharaBody},
        {"HAND_ITEM",Category::CharaBody},{"CLOTH_WET",Category::CharaBody},{"PARTS_DISP",Category::CharaBody},
        {"CHARA_SIZE",Category::CharaBody},{"CHARA_HEIGHT_ADJUST",Category::CharaBody},{"ITEM_ANIM",Category::CharaBody},
        {"CHARA_POS_ADJUST",Category::CharaBody},{"WIND",Category::CharaBody},{"OSAGE_STEP",Category::CharaBody},
        {"OSAGE_MV_CCL",Category::CharaBody},{"CHARA_COLOR",Category::CharaBody},{"EDIT_MOVE_XYZ",Category::CharaBody},
        {"EDIT_INSTRUMENT_ITEM",Category::CharaBody},{"ITEM_ANIM_ATTACH",Category::CharaBody},{"HAND_SCALE",Category::CharaBody},
        {"SHADOW_CAST",Category::CharaBody},{"CHARA_ALPHA",Category::CharaBody},{"ITEM_ALPHA",Category::CharaBody},
        {"AGEAGE_CTRL",Category::CharaBody},
        {"EFFECT",Category::Effect},{"EFFECT_OFF",Category::Effect},{"EDIT_EFFECT",Category::Effect},
        {"SE_EFFECT",Category::Effect},{"MOVIE_PLAY",Category::Effect},{"MOVIE_DISP",Category::Effect},
        {"MOVIE_CUT_CHG",Category::Effect},{"PSE",Category::Effect},
        {"BLOOM",Category::PostFx},{"COLOR_COLLE",Category::PostFx},{"DOF",Category::PostFx},
        {"TONE_TRANS",Category::PostFx},{"SATURATE",Category::PostFx},{"SCENE_FADE",Category::PostFx},
        {"FADE_MODE",Category::PostFx},{"FOG",Category::PostFx},{"SHIMMER",Category::PostFx},
        {"LIGHT_ROT",Category::PostFx},{"LIGHT_POS",Category::PostFx},{"STAGE_LIGHT",Category::PostFx},
        {"CHARA_LIGHT",Category::PostFx},{"SHADOW_RANGE",Category::PostFx},{"TOON",Category::PostFx},
        {"AOTO_CAP",Category::PostFx},{"MAN_CAP",Category::PostFx},{"PV_END_FADEOUT",Category::PostFx},
        {"LYRIC",Category::Lyric},{"EDIT_LYRIC",Category::Lyric},
        {"MODE_SELECT",Category::Control},{"EDIT_MODE_SELECT",Category::Control},
        {"BAR_TIME_SET",Category::Control},{"TARGET_FLYING_TIME",Category::Control},{"TARGET_FLAG",Category::Control},
        {"PV_BRANCH_MODE",Category::Control},{"MUSIC_PLAY",Category::Control},{"PV_END",Category::Control},
        {"TARGET",Category::Gameplay},{"EDIT_TARGET",Category::Gameplay},
    };
    const auto found=table.find(name);
    return found==table.end()?Category::Other:found->second;
}

const std::array<Category,kFtOpcodeCount>& CategoryTable() {
    static const auto table=[] {
        std::array<Category,kFtOpcodeCount> out{};
        for(int i=0;i<kFtOpcodeCount;++i) out[i]=CategoryOf(FtOpcode(i)->name);
        return out;
    }();
    return table;
}

bool IsChara(Category c) { return c==Category::CharaMotion || c==Category::CharaFace || c==Category::CharaMouth || c==Category::CharaBody; }

// 区间型指令：持续到同一轨道（同角色、同分支）的下一条同类指令。
bool IsInterval(int opcode) {
    return opcode==op::ChangeField || opcode==op::DataCamera || opcode==op::SetMotion || opcode==op::Lyric;
}

// 参数 opcode/script/e 为事件；返回区间分组键（同键的指令首尾相接），场景与镜头不分角色。
int IntervalGroup(int opcode,int chara) { return opcode*16+(chara+1); }

void SortLane(Lane& lane,const std::vector<Clip>& clips) {
    std::stable_sort(lane.clips.begin(),lane.clips.end(),[&](int a,int b){return clips[a].startMs<clips[b].startMs;});
    lane.maxSpanMs=0;
    for(int i:lane.clips) lane.maxSpanMs=std::max(lane.maxSpanMs,clips[i].endMs-clips[i].startMs);
}

void AppendJsonString(std::ostringstream& out,std::string_view text) {
    out<<'"';
    for(char c:text) {
        if(c=='"' || c=='\\') out<<'\\'<<c;
        else if(static_cast<unsigned char>(c)<0x20) {char buf[8];std::snprintf(buf,sizeof(buf),"\\u%04x",c);out<<buf;}
        else out<<c;
    }
    out<<'"';
}

const char* LaneKindName(LaneKind k) {
    switch(k) {
    case LaneKind::Field: return "field"; case LaneKind::Camera: return "camera"; case LaneKind::Chara: return "chara";
    case LaneKind::CharaMotion: return "chara_motion"; case LaneKind::CharaFace: return "chara_face";
    case LaneKind::CharaMouth: return "chara_mouth"; case LaneKind::CharaBody: return "chara_body";
    case LaneKind::Effect: return "effect"; case LaneKind::PostFx: return "postfx"; case LaneKind::Fx: return "fx";
    case LaneKind::Lyric: return "lyric"; case LaneKind::Control: return "control"; case LaneKind::Gameplay: return "gameplay"; default: return "other";
    }
}
}

Category OpcodeCategory(int opcode) {
    return opcode>=0 && opcode<kFtOpcodeCount?CategoryTable()[opcode]:Category::Other;
}

const BeatSegment* Timeline::BeatAt(double t) const {
    if(beats.empty()) return nullptr;
    const BeatSegment* found=&beats.front();
    for(const auto& b:beats) if(b.startMs<=t) found=&b; else break;
    return found;
}

std::shared_ptr<const Timeline> BuildTimeline(std::shared_ptr<const DscScript> script) {
    auto tl=std::make_shared<Timeline>();
    tl->script=script;
    if(!script) return tl;
    const auto& s=*script;
    // 时长：PV_END 时刻优先，否则取最后一条事件时刻。
    double lastMs=0,pvEndMs=-1;
    for(const auto& e:s.events) {
        lastMs=std::max(lastMs,TimeToMs(e.time));
        if(e.opcode==op::PvEnd && pvEndMs<0) pvEndMs=TimeToMs(e.time);
    }
    tl->durationMs=std::max(pvEndMs>0?pvEndMs:lastMs,1.0);

    // 区间：每个分组键保存上一条未闭合的区间。
    std::map<std::pair<int,int>,int> open; // (分组键, 分支) → clip 下标
    for(const auto& e:s.events) {
        const Category cat=OpcodeCategory(e.opcode);
        if(cat==Category::Hidden) continue;
        const auto* info=FtOpcode(e.opcode);
        if(info->status!=SemanticStatus::Implemented) ++tl->unconfirmedEvents;
        Clip c;
        c.startMs=c.endMs=TimeToMs(e.time);
        c.eventIndex=e.index;c.opcode=e.opcode;c.branch=e.branch;
        if(IsChara(cat) && info->robFirst) {
            const int rob=s.Param(e,0,-1);
            c.chara=rob>=0 && rob<kMaxCharas?rob:-1;
        }
        switch(e.opcode) {
        case op::ChangeField: c.value=s.Param(e,0);++tl->fieldChanges;break;
        case op::DataCamera: c.value=s.Param(e,1);break;
        case op::SetMotion: c.value=s.Param(e,1);break;
        case op::Lyric: c.value=s.Param(e,0);break;
        case op::SceneFade: c.value=s.Param(e,0);c.endMs=c.startMs+std::max(0,s.Param(e,0));c.instant=c.endMs<=c.startMs;break;
        default: c.value=info->paramCount>0 && !info->robFirst?s.Param(e,0):s.Param(e,1);break;
        }
        if(e.opcode==op::BarTimeSet) {
            const int bpm=s.Param(e,0),beats=s.Param(e,1)+1;
            if(bpm>0 && bpm<1000 && beats>0 && beats<=16) {
                if(!tl->beats.empty() && tl->beats.back().startMs==c.startMs) tl->beats.back()={c.startMs,double(bpm),beats};
                else tl->beats.push_back({c.startMs,double(bpm),beats});
            }
        }
        const int idx=static_cast<int>(tl->clips.size());
        if(IsInterval(e.opcode)) {
            c.instant=false;
            const auto key=std::make_pair(IntervalGroup(e.opcode,c.chara),e.branch);
            // 全局指令会结束各分支的同组区间；分支内指令只结束同分支与全局区间。
            for(int b=0;b<=2;++b) {
                if(e.branch!=0 && b!=0 && b!=e.branch) continue;
                auto it=open.find({key.first,b});
                if(it!=open.end()) {tl->clips[it->second].endMs=std::max(tl->clips[it->second].startMs,c.startMs);open.erase(it);}
            }
            // 歌词序号 0 表示清除歌词，只闭合不新开区间。
            if(e.opcode==op::Lyric && c.value<=0) continue;
            open[key]=idx;
        }
        tl->clips.push_back(c);
    }
    for(auto& [key,idx]:open) tl->clips[idx].endMs=std::max(tl->clips[idx].startMs,tl->durationMs);
    std::sort(tl->beats.begin(),tl->beats.end(),[](const BeatSegment& a,const BeatSegment& b){return a.startMs<b.startMs;});

    // 轨道分配。
    std::array<bool,kMaxCharas> used{};
    for(const auto& c:tl->clips) if(c.chara>=0) used[c.chara]=true;
    auto makeLane=[](LaneKind k,int chara=-1){Lane l;l.kind=k;l.chara=chara;return l;};
    Lane cField=makeLane(LaneKind::Field),cCamera=makeLane(LaneKind::Camera),cChara=makeLane(LaneKind::Chara),cOtherGroup=makeLane(LaneKind::Fx);
    Lane eField=makeLane(LaneKind::Field),eCamera=makeLane(LaneKind::Camera),eEffect=makeLane(LaneKind::Effect),ePost=makeLane(LaneKind::PostFx),
         eLyric=makeLane(LaneKind::Lyric),eControl=makeLane(LaneKind::Control),eGame=makeLane(LaneKind::Gameplay),eOther=makeLane(LaneKind::Other);
    std::array<Lane,kMaxCharas> eMotion,eFace,eMouth,eBody;
    for(int r=0;r<kMaxCharas;++r) {
        eMotion[r]=makeLane(LaneKind::CharaMotion,r);
        eFace[r]=makeLane(LaneKind::CharaFace,r);
        eMouth[r]=makeLane(LaneKind::CharaMouth,r);
        eBody[r]=makeLane(LaneKind::CharaBody,r);
    }
    Lane uMotion=makeLane(LaneKind::CharaMotion,-1),uFace=makeLane(LaneKind::CharaFace,-1),
         uMouth=makeLane(LaneKind::CharaMouth,-1),uBody=makeLane(LaneKind::CharaBody,-1);
    for(int i=0;i<static_cast<int>(tl->clips.size());++i) {
        const auto& c=tl->clips[i];
        switch(OpcodeCategory(c.opcode)) {
        case Category::Field: cField.clips.push_back(i);eField.clips.push_back(i);break;
        case Category::Camera: cCamera.clips.push_back(i);eCamera.clips.push_back(i);break;
        case Category::CharaMotion:
            cChara.clips.push_back(i);
            if(c.chara>=0) eMotion[c.chara].clips.push_back(i); else uMotion.clips.push_back(i);
            break;
        case Category::CharaFace:
            cChara.clips.push_back(i);
            if(c.chara>=0) eFace[c.chara].clips.push_back(i); else uFace.clips.push_back(i);
            break;
        case Category::CharaMouth:
            cChara.clips.push_back(i);
            if(c.chara>=0) eMouth[c.chara].clips.push_back(i); else uMouth.clips.push_back(i);
            break;
        case Category::CharaBody:
            cChara.clips.push_back(i);
            if(c.chara>=0) eBody[c.chara].clips.push_back(i); else uBody.clips.push_back(i);
            break;
        case Category::Effect: cOtherGroup.clips.push_back(i);eEffect.clips.push_back(i);break;
        case Category::PostFx: cOtherGroup.clips.push_back(i);ePost.clips.push_back(i);break;
        case Category::Lyric: cOtherGroup.clips.push_back(i);eLyric.clips.push_back(i);break;
        case Category::Control: cOtherGroup.clips.push_back(i);eControl.clips.push_back(i);break;
        case Category::Gameplay: eGame.clips.push_back(i);break;
        default: cOtherGroup.clips.push_back(i);eOther.clips.push_back(i);break;
        }
    }
    tl->compactLanes={cField,cCamera,cChara,cOtherGroup};
    for(int r=0;r<kMaxCharas;++r) if(used[r]) {
        for(auto* l:{&eMotion[r],&eFace[r],&eMouth[r],&eBody[r]}) if(!l->clips.empty()) tl->charaSubLanes.push_back(*l);
    }
    for(auto* l:{&uMotion,&uFace,&uMouth,&uBody}) if(!l->clips.empty()) tl->charaSubLanes.push_back(*l);
    for(auto* l:{&eEffect,&ePost,&eLyric,&eControl,&eOther,&eGame}) if(!l->clips.empty() || l->kind==LaneKind::Gameplay) tl->otherSubLanes.push_back(*l);
    tl->expandedLanes={eField,eCamera};
    for(const auto& sub:tl->charaSubLanes) tl->expandedLanes.push_back(sub);
    for(const auto& sub:tl->otherSubLanes) tl->expandedLanes.push_back(sub);
    for(auto& l:tl->compactLanes) SortLane(l,tl->clips);
    for(auto& l:tl->charaSubLanes) SortLane(l,tl->clips);
    for(auto& l:tl->otherSubLanes) SortLane(l,tl->clips);
    for(auto& l:tl->expandedLanes) SortLane(l,tl->clips);
    return tl;
}

std::string ExportTimelineJson(const Timeline& tl) {
    std::ostringstream out;
    out.precision(10);
    const auto& s=*tl.script;
    out<<"{\n\"format\":\"DivaDSCTimeline/1\",\n\"signature\":"<<s.signature<<",\"new_layout\":"<<(s.newLayout?"true":"false")
       <<",\"end_found\":"<<(s.endFound?"true":"false")<<",\"total_bytes\":"<<s.totalBytes<<",\"consumed_bytes\":"<<s.consumedBytes
       <<",\"duration_ms\":"<<tl.durationMs<<",\n\"beats\":[";
    for(size_t i=0;i<tl.beats.size();++i) out<<(i?",":"")<<"{\"start_ms\":"<<tl.beats[i].startMs<<",\"bpm\":"<<tl.beats[i].bpm<<",\"beats_per_bar\":"<<tl.beats[i].beatsPerBar<<"}";
    out<<"],\n\"events\":[\n";
    for(size_t i=0;i<s.events.size();++i) {
        const auto& e=s.events[i];
        out<<(i?",\n":"")<<"{\"i\":"<<e.index<<",\"op\":";AppendJsonString(out,FtOpcode(e.opcode)->name);
        out<<",\"opcode\":"<<e.opcode<<",\"offset\":"<<e.byteOffset<<",\"time_ms\":"<<TimeToMs(e.time)<<",\"branch\":"<<e.branch<<",\"params\":[";
        const auto p=s.Params(e);
        for(size_t k=0;k<p.size();++k) out<<(k?",":"")<<p[k];
        out<<"]}";
    }
    out<<"\n],\n\"clips\":[\n";
    for(size_t i=0;i<tl.clips.size();++i) {
        const auto& c=tl.clips[i];
        out<<(i?",\n":"")<<"{\"event\":"<<c.eventIndex<<",\"start_ms\":"<<c.startMs<<",\"end_ms\":"<<c.endMs<<",\"value\":"<<c.value
           <<",\"chara\":"<<c.chara<<",\"branch\":"<<c.branch<<",\"instant\":"<<(c.instant?"true":"false")<<"}";
    }
    out<<"\n],\n\"lanes\":{";
    auto lanes=[&](const char* name,const std::vector<Lane>& list,bool comma) {
        out<<"\""<<name<<"\":[";
        for(size_t i=0;i<list.size();++i) {
            out<<(i?",":"")<<"{\"kind\":\""<<LaneKindName(list[i].kind)<<"\",\"chara\":"<<list[i].chara<<",\"clips\":[";
            for(size_t k=0;k<list[i].clips.size();++k) out<<(k?",":"")<<list[i].clips[k];
            out<<"]}";
        }
        out<<"]"<<(comma?",":"");
    };
    lanes("compact",tl.compactLanes,true);lanes("expanded",tl.expandedLanes,false);
    out<<"}\n}\n";
    return out.str();
}

}
