#include "timeline_view.h"
#include "i18n.h"
#include "ui_theme.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace dsct {
namespace {
using diva::Tr;
using diva::Tx;
using diva::Trf;

// 关键帧闪亮时长（毫秒）。
constexpr double kFlashMs=300.0;

struct Colors {
    ImU32 bg,laneA,laneB,laneHover,text,textDim,gridBeat,gridBar,playhead,activeBorder,selected,overviewBg,windowFrame;
    ImU32 btnBg,btnHover,btnBorder,btnHoverBorder,btnAccentBg,btnAccentText;
    ImU32 scrollTrack,scrollThumb,scrollThumbHover,treeGuide;
    bool isPearl;
};

const Colors& ThemeColors() {
    // Pearl 严格对齐 UI_DESIGN_AND_FRAMEWORK.md Token（0 圆角、#E7EEF3 / #D9F7F8 / #BBCDD7 / #00BFCB / #277C90 / #E55D9F）。
    static const Colors pearl{
        IM_COL32(245,249,252,255),IM_COL32(255,255,255,255),IM_COL32(239,245,248,255),IM_COL32(217,247,248,255),
        IM_COL32(36,68,84,255),IM_COL32(82,107,120,255),IM_COL32(221,231,237,255),IM_COL32(187,205,215,255),
        IM_COL32(229,93,159,255),IM_COL32(39,124,144,255),IM_COL32(229,93,159,255),IM_COL32(221,234,240,255),IM_COL32(39,124,144,255),
        IM_COL32(231,238,243,255),IM_COL32(217,247,248,255),IM_COL32(187,205,215,255),IM_COL32(0,191,203,255),
        IM_COL32(229,93,159,255),IM_COL32(255,255,255,255),
        IM_COL32(231,238,243,210),IM_COL32(187,205,215,255),IM_COL32(157,181,194,255),IM_COL32(187,205,215,200),
        true
    };
    static const Colors classic{
        IM_COL32(17,19,22,255),IM_COL32(26,29,34,255),IM_COL32(22,25,29,255),IM_COL32(38,48,56,255),
        IM_COL32(222,232,236,255),IM_COL32(150,165,172,255),IM_COL32(40,45,52,255),IM_COL32(70,80,90,255),
        IM_COL32(240,110,170,255),IM_COL32(107,224,194,255),IM_COL32(240,110,170,255),IM_COL32(34,38,44,255),IM_COL32(107,224,194,255),
        IM_COL32(34,40,48,235),IM_COL32(51,69,72,255),IM_COL32(66,78,88,220),IM_COL32(107,224,194,255),
        IM_COL32(240,110,170,255),IM_COL32(255,255,255,255),
        IM_COL32(30,35,42,210),IM_COL32(72,88,98,230),IM_COL32(107,224,194,255),IM_COL32(78,100,112,180),
        false
    };
    return diva::CurrentUiTheme()==diva::UiTheme::Pearl?pearl:classic;
}

// 参数 kind 为轨道种类；返回片段主色（不含透明度）。
ImVec4 LaneColor(LaneKind kind) {
    switch(kind) {
    case LaneKind::Field: return {0.00f,0.75f,0.80f,1};
    case LaneKind::Camera: return {0.42f,0.55f,0.84f,1};
    case LaneKind::Chara: case LaneKind::CharaMotion: return {0.95f,0.65f,0.25f,1};
    case LaneKind::CharaFace: return {0.93f,0.45f,0.42f,1};
    case LaneKind::CharaMouth: return {0.88f,0.38f,0.65f,1};
    case LaneKind::CharaBody: return {0.82f,0.72f,0.28f,1};
    case LaneKind::Effect: case LaneKind::Fx: return {0.61f,0.48f,0.82f,1};
    case LaneKind::PostFx: return {0.39f,0.71f,0.54f,1};
    case LaneKind::Lyric: return {0.36f,0.64f,0.79f,1};
    case LaneKind::Control: return {0.32f,0.56f,0.74f,1};
    case LaneKind::Gameplay: return {0.63f,0.67f,0.70f,1};
    default: return {0.56f,0.60f,0.64f,1};
    }
}

// 参数 opcode 为指令编号；用于合并轨上按具体事件类别为关键帧配色。
ImVec4 EventColor(int opcode,LaneKind fallback) {
    switch(OpcodeCategory(opcode)) {
    case Category::CharaMotion: return LaneColor(LaneKind::CharaMotion);
    case Category::CharaFace: return LaneColor(LaneKind::CharaFace);
    case Category::CharaMouth: return LaneColor(LaneKind::CharaMouth);
    case Category::CharaBody: return LaneColor(LaneKind::CharaBody);
    case Category::Effect: return LaneColor(LaneKind::Effect);
    case Category::PostFx: return LaneColor(LaneKind::PostFx);
    case Category::Lyric: return LaneColor(LaneKind::Lyric);
    case Category::Control: return LaneColor(LaneKind::Control);
    default: return LaneColor(fallback);
    }
}

ImU32 WithAlpha(ImVec4 c,float a) { c.w=a; return ImGui::ColorConvertFloat4ToU32(c); }
ImU32 Shade(ImVec4 c,float k,float a) { return WithAlpha({c.x*k,c.y*k,c.z*k,1},a); }
bool HotkeyValid(const std::string& k) { return !k.empty() && k!="none"; }
bool PointInRect(ImVec2 p,ImVec2 a,ImVec2 b) { return p.x>=a.x && p.x<b.x && p.y>=a.y && p.y<b.y; }

std::string LaneName(const Lane& lane) {
    const std::string chara=lane.chara>=0?Trf(Tx::lane_chara_index,{{"index",std::to_string(lane.chara+1)}}):std::string();
    switch(lane.kind) {
    case LaneKind::Field: return Tr(Tx::lane_field);
    case LaneKind::Camera: return Tr(Tx::lane_camera);
    case LaneKind::Chara: return Tr(Tx::lane_chara);
    case LaneKind::CharaMotion: return chara.empty()?Tr(Tx::lane_chara_motion_plain):Trf(Tx::lane_chara_motion,{{"chara",chara}});
    case LaneKind::CharaFace: return chara.empty()?Tr(Tx::lane_chara_face_plain):Trf(Tx::lane_chara_face,{{"chara",chara}});
    case LaneKind::CharaMouth: return chara.empty()?Tr(Tx::lane_chara_mouth_plain):Trf(Tx::lane_chara_mouth,{{"chara",chara}});
    case LaneKind::CharaBody: return chara.empty()?Tr(Tx::lane_chara_body_plain):Trf(Tx::lane_chara_body,{{"chara",chara}});
    case LaneKind::Effect: return Tr(Tx::lane_effect);
    case LaneKind::PostFx: return Tr(Tx::lane_postfx);
    case LaneKind::Fx: return Tr(Tx::lane_fx);
    case LaneKind::Lyric: return Tr(Tx::lane_lyric);
    case LaneKind::Control: return Tr(Tx::lane_control);
    case LaneKind::Gameplay: return Tr(Tx::lane_gameplay);
    default: return Tr(Tx::lane_other);
    }
}

// 参数 opcode 为指令编号；仅对 ReDIVA 语义已确认的指令返回人类可读名称，未确认指令返回 nullptr（不编造含义）。
const char* OpcodeReadableName(int opcode) {
    const OpcodeInfo* info=FtOpcode(opcode);
    if(!info || info->status!=SemanticStatus::Implemented) return nullptr;
    switch(opcode) {
    case 2: return Tr(Tx::op_miku_move);
    case 3: return Tr(Tx::op_miku_rot);
    case 4: return Tr(Tx::op_miku_disp);
    case 5: return Tr(Tx::op_miku_shadow);
    case 6: return Tr(Tx::op_target);
    case 7: return Tr(Tx::op_set_motion);
    case 8: return Tr(Tx::op_set_playdata);
    case 13: return Tr(Tx::op_data_camera);
    case 14: return Tr(Tx::op_change_field);
    case 18: return Tr(Tx::op_eye_anim);
    case 19: return Tr(Tx::op_mouth_anim);
    case 20: return Tr(Tx::op_hand_anim);
    case 21: return Tr(Tx::op_look_anim);
    case 22: return Tr(Tx::op_expression);
    case 23: return Tr(Tx::op_look_camera);
    case 24: return Tr(Tx::op_lyric);
    case 25: return Tr(Tx::op_music_play);
    case 26: return Tr(Tx::op_mode_select);
    case 27: return Tr(Tx::op_edit_motion);
    case 28: return Tr(Tx::op_bar_time_set);
    case 29: return Tr(Tx::op_shadowheight);
    case 30: return Tr(Tx::op_edit_face);
    case 31: return Tr(Tx::op_move_camera);
    case 32: return Tr(Tx::op_pv_end);
    case 33: return Tr(Tx::op_shadowpos);
    case 34: return Tr(Tx::op_edit_lyric);
    case 36: return Tr(Tx::op_edit_mouth);
    case 37: return Tr(Tx::op_set_chara);
    case 38: return Tr(Tx::op_edit_move);
    case 39: return Tr(Tx::op_edit_shadow);
    case 40: return Tr(Tx::op_edit_eyelid);
    case 41: return Tr(Tx::op_edit_eye);
    case 42: return Tr(Tx::op_edit_item);
    case 43: return Tr(Tx::op_edit_effect);
    case 44: return Tr(Tx::op_edit_disp);
    case 46: return Tr(Tx::op_aim);
    case 47: return Tr(Tx::op_hand_item);
    case 48: return Tr(Tx::op_edit_blush);
    case 49: return Tr(Tx::op_near_clip);
    case 50: return Tr(Tx::op_cloth_wet);
    case 52: return Tr(Tx::op_scene_fade);
    case 53: return Tr(Tx::op_tone_trans);
    case 54: return Tr(Tx::op_saturate);
    case 55: return Tr(Tx::op_fade_mode);
    case 56: return Tr(Tx::op_auto_blink);
    case 57: return Tr(Tx::op_parts_disp);
    case 58: return Tr(Tx::op_target_flying_time);
    case 59: return Tr(Tx::op_chara_size);
    case 60: return Tr(Tx::op_chara_height_adjust);
    case 61: return Tr(Tx::op_item_anim);
    case 62: return Tr(Tx::op_chara_pos_adjust);
    case 63: return Tr(Tx::op_scene_rot);
    case 64: return Tr(Tx::op_edit_mot_smooth_len);
    case 65: return Tr(Tx::op_pv_branch_mode);
    case 66: return Tr(Tx::op_data_camera_start);
    case 67: return Tr(Tx::op_movie_play);
    case 68: return Tr(Tx::op_movie_disp);
    case 69: return Tr(Tx::op_wind);
    case 70: return Tr(Tx::op_osage_step);
    case 71: return Tr(Tx::op_osage_mv_ccl);
    case 72: return Tr(Tx::op_chara_color);
    case 73: return Tr(Tx::op_se_effect);
    case 74: return Tr(Tx::op_edit_move_xyz);
    case 75: return Tr(Tx::op_edit_eyelid_anim);
    case 76: return Tr(Tx::op_edit_instrument_item);
    case 77: return Tr(Tx::op_edit_motion_loop);
    case 78: return Tr(Tx::op_edit_expression);
    case 79: return Tr(Tx::op_edit_eye_anim);
    case 80: return Tr(Tx::op_edit_mouth_anim);
    case 81: return Tr(Tx::op_edit_camera);
    case 82: return Tr(Tx::op_edit_mode_select);
    case 83: return Tr(Tx::op_pv_end_fadeout);
    case 85: return Tr(Tx::op_item_anim_attach);
    case 86: return Tr(Tx::op_shadow_range);
    case 87: return Tr(Tx::op_hand_scale);
    case 88: return Tr(Tx::op_light_pos);
    case 90: return Tr(Tx::op_shadow_cast);
    case 91: return Tr(Tx::op_edit_motion_f);
    case 93: return Tr(Tx::op_bloom);
    case 94: return Tr(Tx::op_color_colle);
    case 95: return Tr(Tx::op_dof);
    case 96: return Tr(Tx::op_chara_alpha);
    case 97: return Tr(Tx::op_aoto_cap);
    case 98: return Tr(Tx::op_man_cap);
    case 99: return Tr(Tx::op_toon);
    case 101: return Tr(Tx::op_item_alpha);
    case 102: return Tr(Tx::op_movie_cut_chg);
    case 103: return Tr(Tx::op_chara_light);
    case 104: return Tr(Tx::op_stage_light);
    case 105: return Tr(Tx::op_ageage_ctrl);
    default: return nullptr;
    }
}

// ReDIVA src/CRE/rob/rob.cpp 精确枚举表（mouth_anim_id / expression_id / hand_anim_id / look_anim_id）。
const char* MouthAnimEnum(int id) {
    static constexpr const char* kTable[]={
        "A","E","O","SURPRISE","HE","SMILE","NIYA","CHU","RESET","NULL","I","U","E_DOWN",
        "HAMISE","HAMISE_DOWN","HE_S","HERAHERA","MOGUMOGU","NEKO","SAKEBI","SAKEBI_L","SMILE_L","NEUTRAL",
        "NIYA_OLD","A_OLD","O_OLD","SURPRISE_OLD","HE_OLD","RESET_OLD","I_OLD","U_OLD","E_OLD","SMILE_OLD","CHU_OLD",
        "PSP_A","PSP_E","PSP_O","PSP_SURPRISE","PSP_NIYA","PSP_NIYARI","HAMISE_E","SANKAKU","SHIKAKU"
    };
    return (id>=0 && id<static_cast<int>(std::size(kTable)))?kTable[id]:nullptr;
}

const char* ExpressionEnum(int id) {
    static constexpr const char* kTable[]={
        "SAD","LAUGH","CRY","SURPRISE","WINK_OLD","ADMIRATION","SMILE","SETTLED","DAZZLING","LASCIVIOUS",
        "STRONG","CLARIFYING","GENTLE","NAGASI","RESET","KIRI","UTURO","OMOU","SETUNA","GENKI",
        "YARU","RESET","CLOSE","NULL","MOT_SLOT_1","MOT_SLOT_2","MOT_SLOT_3","MOT_SLOT_4","MOT_SLOT_5","MOT_SLOT_6",
        "MOT_SLOT_7","MOT_SLOT_8","MOT_SLOT_9","MOT_SLOT_10","COOL","KOMARIWARAI","KUMON","KUTSUU","NAKI","NAYAMI",
        "SUPSERIOUS","TSUYOKIWARAI","WINK_L","WINK_R","WINKG_L","WINKG_R","RESET1","RESET2","RESET3","RESET4",
        "RESET5","WINK_FT_OLD","SAD_OLD","SURPRISE_OLD","SMILE_OLD","DAZZLING_OLD","LASCIVIOUS_OLD","STRONG_OLD",
        "CLARIFYING_OLD","GENTLE_OLD","NAGASI_OLD","KIRI_OLD","OMOU_OLD","SETUNA_OLD","NEW_IKARI_OLD","CRY_OLD",
        "LAUGH_OLD","YARU_OLD","ADMIRATION_OLD","GENKI_OLD","SETTLED_OLD","UTURO_OLD","RESET_OLD","CLOSE_OLD",
        "EYEBROW_UP_RIGHT","EYEBROW_UP_LEFT","KOMARIEGAO","KONWAKU"
    };
    return (id>=0 && id<static_cast<int>(std::size(kTable)))?kTable[id]:nullptr;
}

const char* HandAnimEnum(int id) {
    static constexpr const char* kTable[]={
        "OPEN","CLOSE","NORMAL","PEACE","NEGI","GOOD","ONE","SIZEN","PICK","NULL","THREE","MIC","MIC","MIC","RESET"
    };
    return (id>=0 && id<static_cast<int>(std::size(kTable)))?kTable[id]:nullptr;
}

const char* LookAnimEnum(int id) {
    static constexpr const char* kTable[]={
        "UP","DOWN","RIGHT","LEFT","UP_RIGHT","UP_LEFT","DOWN_RIGHT","DOWN_LEFT","RESET","NULL","BASE_MOT",
        "UP_OLD","DOWN_OLD","RIGHT_OLD","LEFT_OLD","UP_RIGHT_OLD","UP_LEFT_OLD","DOWN_RIGHT_OLD","DOWN_LEFT_OLD","RESET_OLD"
    };
    return (id>=0 && id<static_cast<int>(std::size(kTable)))?kTable[id]:nullptr;
}

std::string BranchText(int branch) {
    return branch==1?Tr(Tx::detail_branch_fail):branch==2?Tr(Tx::detail_branch_success):Tr(Tx::detail_branch_global);
}

const std::string* FindLyricText(const std::unordered_map<int,std::string>* lyrics,int index) {
    if(!lyrics || index<=0) return nullptr;
    const auto it=lyrics->find(index);
    return it!=lyrics->end() && !it->second.empty()?&it->second:nullptr;
}

// 格式化参数值为可读文本（含 ReDIVA 枚举 / 布尔 / 角色 / 颜色 / 歌词）；语义未确认指令保持原始数值。
std::string FormatParamValue(int opcode,const ParamInfo* p,int32_t raw,const std::unordered_map<int,std::string>* lyrics=nullptr) {
    const OpcodeInfo* info=FtOpcode(opcode);
    if(info && info->status==SemanticStatus::Implemented && p) {
        const char* name=p->name;
        if(std::strcmp(name,"lyric_index")==0) {
            if(const auto* txt=FindLyricText(lyrics,raw)) return std::to_string(raw)+" · "+*txt;
        }
        if(std::strcmp(name,"rob_id")==0 && raw>=0 && raw<kMaxCharas)
            return Trf(Tx::lane_chara_index,{{"index",std::to_string(raw+1)}});
        if(std::strcmp(name,"mouth_anim_id")==0) {
            if(const char* e=MouthAnimEnum(raw)) return std::string(e)+" ("+std::to_string(raw)+")";
        }
        if(std::strcmp(name,"expression_id")==0) {
            if(const char* e=ExpressionEnum(raw)) return std::string(e)+" ("+std::to_string(raw)+")";
        }
        if(std::strcmp(name,"hand_anim_id")==0) {
            if(const char* e=HandAnimEnum(raw)) return std::string(e)+" ("+std::to_string(raw)+")";
        }
        if(std::strcmp(name,"look_anim_id")==0) {
            if(const char* e=LookAnimEnum(raw)) return std::string(e)+" ("+std::to_string(raw)+")";
        }
        if(std::strcmp(name,"hand_index")==0) {
            if(raw==0) return std::string(Tr(Tx::detail_hand_left))+" (0)";
            if(raw==1) return std::string(Tr(Tx::detail_hand_right))+" (1)";
        }
        if(std::strcmp(name,"hand")==0 && opcode==87) { // HAND_SCALE: 0=右, 1=左（ReDIVA pv_game_pv_data.cpp:1901）
            if(raw==0) return std::string(Tr(Tx::detail_hand_right))+" (0)";
            if(raw==1) return std::string(Tr(Tx::detail_hand_left))+" (1)";
        }
        if(std::strcmp(name,"branch_mode")==0 && raw>=0 && raw<=2)
            return BranchText(raw)+" ("+std::to_string(raw)+")";
        if(std::strcmp(name,"disp")==0 || std::strcmp(name,"enable")==0 || std::strcmp(name,"play")==0
            || std::strcmp(name,"state")==0 || std::strcmp(name,"attach")==0 || std::strcmp(name,"shadow_cast")==0) {
            if(raw==0) return std::string(Tr(Tx::detail_val_off))+" (0)";
            if(raw==1) return std::string(Tr(Tx::detail_val_on))+" (1)";
        }
        if(std::strcmp(name,"color")==0 && opcode==op::Lyric) {
            char hex[16];std::snprintf(hex,sizeof(hex),"#%08X",static_cast<unsigned>(raw));
            return hex;
        }
        if(p->scale!=1.0f) {
            char buf[32];std::snprintf(buf,sizeof(buf),"%.3f",raw*p->scale);
            return buf;
        }
    }
    return std::to_string(raw);
}

// 参数 ms 为毫秒；返回 mm:ss.cc。
std::string FormatTime(double ms) {
    if(ms<0) ms=0;
    const long long cs=static_cast<long long>(ms/10.0);
    char buf[32];std::snprintf(buf,sizeof(buf),"%02lld:%02lld.%02lld",cs/6000,(cs/100)%60,cs%100);
    return buf;
}

// 参数 clip 为片段；返回片段上显示的短标签（纯数字，不需翻译）。
std::string ClipLabel(const Clip& c) {
    char buf[32];
    std::snprintf(buf,sizeof(buf),"#%d",c.value);
    return buf;
}

std::string ZoomText(const Timeline& tl,int zoom) {
    zoom=std::clamp(zoom,0,kZoomLevels-1);
    if(!tl.beats.empty()) return Trf(Tx::mode_zoom_bars,{{"count",std::to_string(kZoomBars[zoom])}});
    return Trf(Tx::mode_zoom_seconds,{{"count",std::to_string(kZoomSeconds[zoom])}});
}

// 参数 list/timeline/view 为轨道、时间线、视窗；返回第一个可能可见的片段位置（区间可能从视窗之前开始）。
size_t FirstVisible(const Lane& lane,const Timeline& tl,const ViewWindow& view) {
    const double from=view.startMs-lane.maxSpanMs-1.0;
    return static_cast<size_t>(std::lower_bound(lane.clips.begin(),lane.clips.end(),from,
        [&](int idx,double t){return tl.clips[idx].startMs<t;})-lane.clips.begin());
}

// 绘制矢量小箭头：dir 0=右, 1=下, 2=上。
void DrawArrow(ImDrawList* dl,ImVec2 c,float r,int dir,ImU32 color) {
    if(dir==0) dl->AddTriangleFilled({c.x-r*0.55f,c.y-r*0.85f},{c.x+r*0.75f,c.y},{c.x-r*0.55f,c.y+r*0.85f},color);
    else if(dir==1) dl->AddTriangleFilled({c.x-r*0.85f,c.y-r*0.45f},{c.x+r*0.85f,c.y-r*0.45f},{c.x,c.y+r*0.75f},color);
    else dl->AddTriangleFilled({c.x-r*0.85f,c.y+r*0.55f},{c.x+r*0.85f,c.y+r*0.55f},{c.x,c.y-r*0.65f},color);
}

// 对齐 ui_theme.cpp 的 18° 斜切平行四边形路径（Pearl 顶栏按钮）。
void SlantPath(ImDrawList* dl,ImVec2 minP,ImVec2 maxP,float skew) {
    dl->PathLineTo({minP.x+skew,minP.y});
    dl->PathLineTo({maxP.x,minP.y});
    dl->PathLineTo({maxP.x-skew,maxP.y});
    dl->PathLineTo({minP.x,maxP.y});
}

// 顶栏按钮：Pearl 下为 0 圆角 18° 斜切平行四边形（同 ThemedTabButton）；Classic 下为小圆角暗色按钮。
struct ButtonState { bool hovered=false; bool clicked=false; };
ButtonState DrawHeaderButton(ImDrawList* dl,ImFont* font,float fontSize,ImVec2 minP,ImVec2 maxP,const char* text,int arrowDir,bool accentOnHover,float scale,const Colors& col,ImVec2 mousePos) {
    ButtonState st;
    st.hovered=PointInRect(mousePos,minP,maxP);
    st.clicked=st.hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    const float h=maxP.y-minP.y;
    const float border=std::max(1.0f,std::round(scale));
    const bool useAccent=accentOnHover && st.hovered;
    const ImU32 fill=useAccent?col.btnAccentBg:(st.hovered?col.btnHover:col.btnBg);
    const ImU32 stroke=useAccent?col.btnAccentBg:(st.hovered?col.btnHoverBorder:col.btnBorder);
    const ImU32 fg=useAccent?col.btnAccentText:col.text;
    if(col.isPearl) {
        const float skew=std::round(h*0.32f);
        SlantPath(dl,minP,maxP,skew);
        dl->PathFillConvex(fill);
        if(!useAccent) {
            SlantPath(dl,minP,maxP,skew);
            dl->PathStroke(stroke,ImDrawFlags_Closed,border);
        }
    } else {
        const float rad=std::round(4*scale);
        dl->AddRectFilled(minP,maxP,fill,rad);
        dl->AddRect(minP,maxP,stroke,rad,0,border);
    }
    const float tw=font->CalcTextSizeA(fontSize,FLT_MAX,0,text).x;
    const float arrowSpace=arrowDir>=0?std::round(10*scale):0.0f;
    const float tx=minP.x+((maxP.x-minP.x)-(tw+arrowSpace))*0.5f;
    const float ty=minP.y+(h-fontSize)*0.5f;
    dl->AddText(font,fontSize,{tx,ty},fg,text);
    if(arrowDir>=0) DrawArrow(dl,{tx+tw+std::round(6*scale),(minP.y+maxP.y)*0.5f},std::round(3.5f*scale),arrowDir,useAccent?col.btnAccentText:col.textDim);
    return st;
}

void BeginCompactTooltip(float scale) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{std::round(10.0f*scale),std::round(6.0f*scale)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{std::round(6.0f*scale),std::round(4.0f*scale)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,std::max(1.0f,std::round(scale)));
    ImGui::BeginTooltip();
}

void EndCompactTooltip() {
    ImGui::EndTooltip();
    ImGui::PopStyleVar(3);
}

void ShowCompactTextTooltip(float scale,const char* text) {
    BeginCompactTooltip(scale);
    ImGui::TextUnformatted(text);
    EndCompactTooltip();
}

void ShowHotkeysTooltip(const HotkeyLabels& hk,bool seekAvailable,float scale) {
    BeginCompactTooltip(scale);
    ImGui::TextUnformatted(Tr(Tx::hint_hotkeys_title));
    ImGui::Separator();
    auto line=[](const std::string& s){ImGui::TextUnformatted(s.c_str());};
    if(HotkeyValid(hk.cycleHeight)) line(Trf(Tx::hint_hotkey_height,{{"key",hk.cycleHeight}}));
    if(HotkeyValid(hk.toggleSide)) line(Trf(Tx::hint_hotkey_side,{{"key",hk.toggleSide}}));
    if(HotkeyValid(hk.togglePlayhead)) line(Trf(Tx::hint_hotkey_playhead,{{"key",hk.togglePlayhead}}));
    if(HotkeyValid(hk.zoomIn) && HotkeyValid(hk.zoomOut)) line(Trf(Tx::hint_hotkey_zoom,{{"in",hk.zoomIn},{"out",hk.zoomOut}}));
    if(HotkeyValid(hk.toggleGameplay)) line(Trf(Tx::hint_hotkey_gameplay,{{"key",hk.toggleGameplay}}));
    ImGui::Spacing();
    ImGui::TextDisabled("%s",Tr(Tx::hint_hotkey_mouse));
    if(seekAvailable) ImGui::TextDisabled("%s",Tr(Tx::seek_hotkey_hint));
    EndCompactTooltip();
}

// 查找距离 targetMs 最近的安全锚点时间；无锚点时返回 targetMs。
double NearestAnchorMs(const std::vector<SeekAnchor>* anchors,double targetMs) {
    if(!anchors || anchors->empty()) return targetMs;
    auto it=std::lower_bound(anchors->begin(),anchors->end(),targetMs,
        [](const SeekAnchor& a,double t){return a.timeMs<t;});
    if(it==anchors->begin()) return it->timeMs;
    if(it==anchors->end()) return anchors->back().timeMs;
    const auto prev=std::prev(it);
    return (targetMs-prev->timeMs)<=(it->timeMs-targetMs)?prev->timeMs:it->timeMs;
}

// 悬停参数提示卡片：显示可读指令名 + 歌词正文（若为歌词指令）+ IDE 风格行内参数（参数名: 枚举/值），参数较多时自动换行。
void ShowClipTooltip(const Timeline& tl,int clipIdx,const std::unordered_map<int,std::string>* lyrics,float scale,bool pinnedPos,ImVec2 pos) {
    if(clipIdx<0 || clipIdx>=static_cast<int>(tl.clips.size())) return;
    const Clip& c=tl.clips[clipIdx];
    const DscScript& script=*tl.script;
    const DscEvent& e=script.events[c.eventIndex];
    const OpcodeInfo* info=FtOpcode(e.opcode);
    const char* rawName=info->name;
    const char* readable=OpcodeReadableName(e.opcode);
    const std::string timeStr=FormatTime(c.startMs);
    std::string header;
    if(readable) {
        if(c.chara>=0) {
            const std::string chara=Trf(Tx::lane_chara_index,{{"index",std::to_string(c.chara+1)}});
            header=Trf(Tx::detail_tooltip_readable_chara,{{"chara",chara},{"label",readable},{"name",rawName},{"time",timeStr}});
        } else {
            header=Trf(Tx::detail_tooltip_readable,{{"label",readable},{"name",rawName},{"time",timeStr}});
        }
    } else {
        header=Trf(Tx::detail_tooltip,{{"name",rawName},{"time",timeStr}});
    }

    if(pinnedPos) ImGui::SetNextWindowPos(pos,ImGuiCond_Always,{0,1});
    BeginCompactTooltip(scale);
    ImGui::TextUnformatted(header.c_str());
    const float maxRowW=std::round(460.0f*scale);
    if((e.opcode==op::Lyric || e.opcode==34)) {
        if(const auto* txt=FindLyricText(lyrics,script.Param(e,0))) {
            ImGui::Separator();
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+maxRowW);
            ImGui::TextUnformatted(txt->c_str());
            ImGui::PopTextWrapPos();
        }
    }
    const auto params=script.Params(e);
    if(!params.empty()) {
        ImGui::Separator();
        const float itemGap=std::round(12.0f*scale);
        const float kvGap=std::round(3.0f*scale);
        float rowW=0.0f;
        for(int k=0;k<static_cast<int>(params.size());++k) {
            const ParamInfo* p=nullptr;
            for(int j=0;j<info->paramCount;++j) if(info->params[j].index==k) p=&info->params[j];
            std::string key=p?std::string(p->name):("p"+std::to_string(k));
            key+=":";
            // 歌词正文已在上方单独一行高亮显示，下方参数行保持简洁序号即可。
            const std::string val=FormatParamValue(e.opcode,p,params[k],nullptr);
            const float kw=ImGui::CalcTextSize(key.c_str()).x;
            const float vw=ImGui::CalcTextSize(val.c_str()).x;
            const float tokenW=kw+kvGap+vw;
            if(rowW>0.0f) {
                if(rowW+itemGap+tokenW>maxRowW) {
                    rowW=0.0f;
                } else {
                    ImGui::SameLine(0.0f,itemGap);
                    rowW+=itemGap;
                }
            }
            ImGui::TextDisabled("%s",key.c_str());
            ImGui::SameLine(0.0f,kvGap);
            ImGui::TextUnformatted(val.c_str());
            rowW+=tokenW;
        }
    }
    EndCompactTooltip();
}

struct DisplayLane {
    const Lane* lane=nullptr;
    int groupKind=0; // 0=普通轨道, 1=角色分组头, 2=其他分组头
    bool groupExpanded=false;
    bool isSubLane=false;
};
}

void TimelineView::SetTimeline(std::shared_ptr<const Timeline> value) {
    timeline=std::move(value);
    selected=-1;freeView=false;laneScroll=0;dragging=false;draggingOverview=false;draggingScroll=false;pages.Reset();
}

void TimelineView::CycleHeight() {
    if(settings.height==HeightMode::Hidden) Show();
    else Hide();
}

void TimelineView::Hide() {
    if(settings.height!=HeightMode::Hidden) lastVisibleHeight=settings.height;
    settings.height=HeightMode::Hidden;
    dragging=false;draggingOverview=false;draggingScroll=false;
}

void TimelineView::Show() {
    settings.height=lastVisibleHeight==HeightMode::Hidden?HeightMode::Compact:lastVisibleHeight;
    pullTabVisible=false;
}

void TimelineView::ToggleCharaExpanded() {
    charaExpanded=!charaExpanded;
}

void TimelineView::ToggleOtherExpanded() {
    otherExpanded=!otherExpanded;
}

void TimelineView::ZoomIn() { settings.zoom=std::max(0,settings.zoom-1); customZoomMs=0; freeView=false; pages.Reset(); }
void TimelineView::ZoomOut() { settings.zoom=std::min(kZoomLevels-1,settings.zoom+1); customZoomMs=0; freeView=false; pages.Reset(); }
void TimelineView::TogglePlayheadMode() { settings.playhead=settings.playhead==PlayheadMode::Page?PlayheadMode::Scroll:PlayheadMode::Page; freeView=false; pages.Reset(); }
void TimelineView::ToggleSide() { settings.side=settings.side==DockSide::Bottom?DockSide::Top:DockSide::Bottom; }
void TimelineView::OnSeek() { freeView=false; pages.Reset(); }

TimelineFrameOutput TimelineView::DrawPullTab(const TimelineFrameInput& in) {
    TimelineFrameOutput out;
    const auto* vp=ImGui::GetMainViewport();
    const float W=vp->Size.x,H=vp->Size.y,s=in.uiScale;
    const ImGuiIO& io=ImGui::GetIO();
    const bool mouseInVp=io.MousePos.x>=vp->Pos.x && io.MousePos.x<=vp->Pos.x+W && io.MousePos.y>=vp->Pos.y && io.MousePos.y<=vp->Pos.y+H;
    const float triggerBand=std::round((pullTabVisible?54.0f:34.0f)*s);
    const bool nearEdge=in.forcePullTab || (mouseInVp && (settings.side==DockSide::Bottom
        ? (io.MousePos.y>=vp->Pos.y+H-triggerBand)
        : (io.MousePos.y<=vp->Pos.y+triggerBand)));
    pullTabVisible=nearEdge;
    if(!pullTabVisible) return out;

    const Colors& col=ThemeColors();
    ImFont* labelFont=in.labelFont?in.labelFont:ImGui::GetFont();
    const float labelSize=labelFont->FontSize;
    const std::string title=in.title?std::string(in.title):std::string(Tr(Tx::app_title));
    const std::string label=HotkeyValid(in.hotkeys.cycleHeight)
        ? Trf(Tx::action_pull_tab_key,{{"title",title},{"key",in.hotkeys.cycleHeight}})
        : Trf(Tx::action_pull_tab,{{"title",title}});
    const float textW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,label.c_str()).x;
    const float cut=std::round(8*s);
    const float tabW=std::max(std::round(210*s),textW+std::round(44*s)+cut*2);
    const float tabH=std::round(32*s);
    const float tabX=std::round(vp->Pos.x+(W-tabW)*0.5f);
    const float tabY=settings.side==DockSide::Bottom?vp->Pos.y+H-tabH:vp->Pos.y;

    ImGui::SetNextWindowPos({tabX,tabY});
    ImGui::SetNextWindowSize({tabW,tabH});
    ImGui::SetNextWindowBgAlpha(0);
    const ImGuiWindowFlags flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings
        |ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::Begin("###dsc-pull-tab",nullptr,flags);
    ImDrawList* dl=ImGui::GetWindowDrawList();
    const ImVec2 a{tabX,tabY},b{tabX+tabW,tabY+tabH};
    const bool hovered=PointInRect(io.MousePos,a,b);
    ImVec4 bg=ImGui::ColorConvertU32ToFloat4(hovered?col.btnHover:col.bg);
    bg.w=hovered?0.97f:std::max(0.88f,settings.opacity);
    const float border=std::max(1.0f,std::round(s));
    if(col.isPearl) {
        // Pearl 规范：0 圆角 45° 梯形切角标签 + 深青主线与左侧桃粉短块。
        auto trapPath=[&] {
            if(settings.side==DockSide::Bottom) {
                dl->PathLineTo({a.x+cut,a.y}); dl->PathLineTo({b.x-cut,a.y});
                dl->PathLineTo({b.x,b.y}); dl->PathLineTo({a.x,b.y});
            } else {
                dl->PathLineTo({a.x,a.y}); dl->PathLineTo({b.x,a.y});
                dl->PathLineTo({b.x-cut,b.y}); dl->PathLineTo({a.x+cut,b.y});
            }
        };
        trapPath(); dl->PathFillConvex(ImGui::ColorConvertFloat4ToU32(bg));
        trapPath(); dl->PathStroke(hovered?col.btnHoverBorder:col.btnBorder,ImDrawFlags_Closed,border);
        const float lineH=std::max(2.0f,std::round(2*s));
        const float edgeY=settings.side==DockSide::Bottom?a.y:b.y-lineH;
        dl->AddRectFilled({a.x+cut,edgeY},{b.x-cut,edgeY+lineH},col.windowFrame);
        dl->AddRectFilled({a.x+cut,edgeY},{a.x+cut+std::round(44*s),edgeY+lineH},col.playhead);
    } else {
        const float rad=std::round(6*s);
        const ImDrawFlags corners=settings.side==DockSide::Bottom?ImDrawFlags_RoundCornersTop:ImDrawFlags_RoundCornersBottom;
        dl->AddRectFilled(a,b,ImGui::ColorConvertFloat4ToU32(bg),rad,corners);
        dl->AddRect(a,b,hovered?col.btnHoverBorder:col.windowFrame,rad,corners,border);
    }
    const float arrowR=std::round(4.0f*s);
    const float contentW=textW+std::round(14*s);
    const float startX=a.x+(tabW-contentW)*0.5f;
    DrawArrow(dl,{startX+arrowR,(a.y+b.y)*0.5f},arrowR,settings.side==DockSide::Bottom?2:1,col.playhead);
    dl->AddText(labelFont,labelSize,{startX+std::round(14*s),a.y+(tabH-labelSize)*0.5f},col.text,label.c_str());
    out.wantsMouse=hovered;
    out.occupiedHeight=tabH;
    if(hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) Show();
    ImGui::End();
    ImGui::PopStyleVar(2);
    return out;
}

TimelineFrameOutput TimelineView::Draw(const TimelineFrameInput& in) {
    TimelineFrameOutput out;
    if(!timeline) {wasPaused=in.paused;return out;}
    if(settings.height==HeightMode::Hidden) {
        wasPaused=in.paused;
        return DrawPullTab(in);
    }
    const Timeline& tl=*timeline;
    const Colors& col=ThemeColors();
    const float s=in.uiScale;
    ImFont* labelFont=in.labelFont?in.labelFont:ImGui::GetFont();
    const float labelSize=labelFont->FontSize;
    const auto* vp=ImGui::GetMainViewport();
    const float W=vp->Size.x,H=vp->Size.y;

    // 恢复播放时退出自由浏览，回到播放头所在页。
    if(wasPaused && !in.paused) {freeView=false;dragging=false;draggingOverview=false;draggingScroll=false;pages.Reset();}
    wasPaused=in.paused;
    if(settings.height!=HeightMode::Hidden) lastVisibleHeight=settings.height;

    const bool expanded=settings.height==HeightMode::Expanded;
    const bool hasCharaSubs=!tl.charaSubLanes.empty();
    bool hasOtherSubs=false;
    for(const auto& sub:tl.otherSubLanes) if(sub.kind!=LaneKind::Gameplay || settings.showGameplay) {hasOtherSubs=true;break;}
    std::vector<DisplayLane> lanes;
    for(const auto& lane:tl.compactLanes) {
        if(lane.kind==LaneKind::Chara) {
            lanes.push_back({&lane,hasCharaSubs?1:0,hasCharaSubs && charaExpanded,false});
            if(hasCharaSubs && charaExpanded) {
                for(const auto& sub:tl.charaSubLanes) lanes.push_back({&sub,0,false,true});
            }
        } else if(lane.kind==LaneKind::Fx) {
            lanes.push_back({&lane,hasOtherSubs?2:0,hasOtherSubs && otherExpanded,false});
            if(hasOtherSubs && otherExpanded) {
                for(const auto& sub:tl.otherSubLanes) {
                    if(sub.kind==LaneKind::Gameplay && !settings.showGameplay) continue;
                    lanes.push_back({&sub,0,false,true});
                }
            }
        } else {
            lanes.push_back({&lane,0,false,false});
        }
    }

    const float pad=std::round(8*s),headerH=std::round(labelSize+10*s),overviewH=std::round(6*s),rulerH=std::round(labelSize+4*s);
    const float laneH=std::round((expanded?22.0f:24.0f)*s),laneGap=std::max(1.0f,std::round(1*s));
    const float arrowIndent=std::round(15*s),subIndent=std::round(18*s);
    // 轨道名列宽按最长译名自适应，限制在 110~220 像素（1080p 基准）。
    float labelW=std::round(110*s);
    for(const auto& dlane:lanes) {
        const float extra=dlane.isSubLane?subIndent:(dlane.groupKind!=0?arrowIndent:0.0f);
        labelW=std::max(labelW,extra+labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,LaneName(*dlane.lane).c_str()).x+std::round(16*s));
    }
    labelW=std::min(labelW,std::round(220*s));

    const float lanesFull=static_cast<float>(lanes.size())*(laneH+laneGap);
    const bool anyGroupOpen=charaExpanded || otherExpanded;
    const float lanesMax=anyGroupOpen?std::round(H*0.38f):lanesFull;
    const float lanesH=std::min(lanesFull,lanesMax);
    const bool needScroll=lanesFull>lanesH+1.0f;
    const float scrollBarW=needScroll?std::round(10*s):0.0f;
    const float scrollBarGap=needScroll?std::round(4*s):0.0f;
    const float totalH=pad+headerH+overviewH+std::round(4*s)+rulerH+lanesH+pad;
    const float top=settings.side==DockSide::Bottom?vp->Pos.y+H-totalH:vp->Pos.y;

    // 视窗：自由浏览时由用户控制，否则按播放头模式（保留滚轮缩放后的 customZoomMs）。
    if(!freeView) view=pages.Update(tl,in.playheadMs,settings.zoom,settings.playhead,customZoomMs);
    else view=freeWindow;

    ImGui::SetNextWindowPos({vp->Pos.x,top});
    ImGui::SetNextWindowSize({W,totalH});
    ImGui::SetNextWindowBgAlpha(0);
    const ImGuiWindowFlags flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings
        |ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::Begin("###dsc-timeline",nullptr,flags);
    ImGui::PopStyleVar(2);
    ImDrawList* dl=ImGui::GetWindowDrawList();
    const ImGuiIO& io=ImGui::GetIO();
    const ImVec2 origin{vp->Pos.x,top};
    {
        ImVec4 bg=ImGui::ColorConvertU32ToFloat4(col.bg);bg.w=settings.opacity;
        dl->AddRectFilled(origin,{origin.x+W,origin.y+totalH},ImGui::ColorConvertFloat4ToU32(bg));
        // Pearl 风格：靠游戏画面一侧画 2px 深青细线与粉色短块。
        const float edgeY=settings.side==DockSide::Bottom?origin.y:origin.y+totalH-std::round(2*s);
        dl->AddRectFilled({origin.x,edgeY},{origin.x+W,edgeY+std::round(2*s)},col.windowFrame);
        dl->AddRectFilled({origin.x,edgeY},{origin.x+std::round(150*s),edgeY+std::round(2*s)},col.playhead);
    }

    const float rightEdge=origin.x+W-pad;
    const float x0=origin.x+pad+labelW,x1=rightEdge-scrollBarW-scrollBarGap;
    const float clipW=std::max(1.0f,x1-x0);
    auto X=[&](double t){return x0+static_cast<float>((t-view.startMs)/view.lengthMs)*clipW;};
    auto T=[&](float x){return view.startMs+double(x-x0)/clipW*view.lengthMs;};

    bool interactiveHovered=false;
    bool pendingHide=false;

    // 标题行 + 右侧斜切按钮（对齐 Pearl ThemedTabButton 风格：18° 平行四边形、0 圆角；仅留快捷键与隐藏两项）。
    float y=origin.y+pad;
    {
        const float btnH=std::round(headerH-2*s);
        const float btnY0=y,btnY1=y+btnH;
        const float skewExtra=col.isPearl?std::round(btnH*0.32f):0.0f;
        const float btnGap=col.isPearl?std::round(3*s):std::round(6*s);
        const float btnPadX=std::round(9*s);
        float btnRight=rightEdge;

        // 1. 隐藏按钮（最右侧，悬停桃粉强调）
        const char* hideLabel=Tr(Tx::action_hide);
        const float hideW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,hideLabel).x+btnPadX*2+skewExtra+std::round(10*s);
        const ButtonState hideBtn=DrawHeaderButton(dl,labelFont,labelSize,{btnRight-hideW,btnY0},{btnRight,btnY1},
            hideLabel,settings.side==DockSide::Bottom?1:2,true,s,col,io.MousePos);
        if(hideBtn.hovered) {
            interactiveHovered=true;
            const std::string tip=HotkeyValid(in.hotkeys.cycleHeight)
                ? Trf(Tx::action_hide_tip_key,{{"key",in.hotkeys.cycleHeight}})
                : std::string(Tr(Tx::action_hide_tip));
            ShowCompactTextTooltip(s,tip.c_str());
        }
        if(hideBtn.clicked) pendingHide=true;
        btnRight-=hideW-skewExtra*0.65f+btnGap;

        // 2. 快捷键提示标签
        const char* keysLabel=Tr(Tx::action_hotkeys);
        const float keysW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,keysLabel).x+btnPadX*2+skewExtra;
        const ButtonState keysBtn=DrawHeaderButton(dl,labelFont,labelSize,{btnRight-keysW,btnY0},{btnRight,btnY1},
            keysLabel,-1,false,s,col,io.MousePos);
        if(keysBtn.hovered) {
            interactiveHovered=true;
            ShowHotkeysTooltip(in.hotkeys,in.seek.available,s);
        }
        btnRight-=keysW+std::round(12*s);

        std::string left=in.title?std::string(in.title)+"   ":std::string();
        left+=FormatTime(in.playheadMs)+" / "+FormatTime(tl.durationMs);
        const char* modeName=freeView?Tr(Tx::mode_free):settings.playhead==PlayheadMode::Page?Tr(Tx::mode_page):Tr(Tx::mode_scroll);
        const std::string zoomLabel=customZoomMs>0.0
            ? Trf(Tx::mode_zoom_seconds,{{"count",std::to_string(std::max(1,static_cast<int>(std::round(customZoomMs/1000.0))))}})
            : ZoomText(tl,settings.zoom);
        std::string mid=Trf(Tx::mode_status_line,{{"mode",modeName},{"zoom",zoomLabel}})
            +"  ·  "+(in.paused?Tr(Tx::mode_paused):Tr(Tx::mode_playing));
        if(in.seek.available) {
            if(in.seek.busy) mid+=std::string("  ·  ")+Tr(Tx::seek_busy);
            else if(in.seek.selectedMs>=0.0) mid+=std::string("  ·  ")+Trf(Tx::seek_selected,{{"time",FormatTime(in.seek.selectedMs)}});
        }
        const char* hint=in.paused?Tr(Tx::hint_paused):Tr(Tx::hint_playing);
        const float ty=y+(headerH-labelSize)*0.5f-std::round(1*s);
        dl->AddText(labelFont,labelSize,{origin.x+pad,ty},col.text,left.c_str());
        const float leftW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,left.c_str()).x;
        const float midW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,mid.c_str()).x;
        const float hintW=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,hint).x;
        const float midX=std::max(origin.x+pad+leftW+20*s,origin.x+(W-midW)*0.5f);
        if(midX+midW<btnRight-8*s) dl->AddText(labelFont,labelSize,{midX,ty},col.textDim,mid.c_str());
        if(btnRight-hintW>midX+midW+20*s) dl->AddText(labelFont,labelSize,{btnRight-hintW,ty},col.textDim,hint);
    }
    y+=headerH;

    // 全曲缩略条：场景色块 + PVSeek 安全锚点 + 当前页框（暂停时支持点击/拖动平移自由浏览）+ 播放头。
    {
        const float ox0=origin.x+pad,ox1=rightEdge,ow=std::max(1.0f,ox1-ox0);
        const bool hoverOverview=in.paused && PointInRect(io.MousePos,{ox0,y-std::round(4*s)},{ox1,y+overviewH+std::round(4*s)});
        if(hoverOverview) {
            interactiveHovered=true;
            if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) draggingOverview=true;
        }
        if(draggingOverview) {
            interactiveHovered=true;
            if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)) draggingOverview=false;
            else {
                const double centerMs=std::clamp(double(io.MousePos.x-ox0)/ow,0.0,1.0)*tl.durationMs;
                const double maxStart=std::max(0.0,tl.durationMs-view.lengthMs);
                freeWindow.lengthMs=view.lengthMs;
                freeWindow.startMs=std::clamp(centerMs-view.lengthMs*0.5,0.0,maxStart);
                freeView=true;view=freeWindow;
            }
        }
        dl->AddRectFilled({ox0,y},{ox1,y+overviewH},col.overviewBg);
        auto OX=[&](double t){return ox0+static_cast<float>(std::clamp(t/tl.durationMs,0.0,1.0))*ow;};
        if(!tl.compactLanes.empty()) {
            const auto& field=tl.compactLanes.front();
            const ImVec4 fc=LaneColor(LaneKind::Field);
            int n=0;
            for(int idx:field.clips) {
                const auto& c=tl.clips[idx];
                if(c.instant) continue;
                dl->AddRectFilled({OX(c.startMs),y},{std::max(OX(c.endMs),OX(c.startMs)+1),y+overviewH},Shade(fc,(n++%2)?0.75f:1.0f,0.85f));
            }
        }
        if(in.seek.available && in.seek.anchors) {
            const ImU32 anchorCol=col.isPearl?IM_COL32(255,255,255,210):IM_COL32(255,255,255,170);
            for(const auto& a:*in.seek.anchors) {
                if(a.kind==2) continue; // 缩略条仅标动作安全点与起点，避免切场过多挤成一片
                const float ax=std::round(OX(a.timeMs));
                dl->AddLine({ax,y},{ax,y+overviewH},anchorCol,1.0f);
            }
        }
        if(in.seek.available && in.seek.selectedMs>=0.0) {
            const float sx=std::round(OX(in.seek.selectedMs));
            dl->AddRectFilled({sx-1,y-std::round(2*s)},{sx+1,y+overviewH+std::round(2*s)},col.btnHoverBorder);
        }
        dl->AddRect({OX(view.startMs)-1,y-std::round(2*s)},{OX(view.EndMs())+1,y+overviewH+std::round(2*s)},
            (hoverOverview || draggingOverview)?col.btnHoverBorder:col.activeBorder,0,0,std::max(1.0f,std::round(1.5f*s)));
        const float px=OX(in.playheadMs);
        dl->AddRectFilled({px-1,y-std::round(2*s)},{px+1,y+overviewH+std::round(2*s)},col.playhead);
    }
    y+=overviewH+std::round(4*s);

    // 标尺与网格（联动 PVSeek 时在标尺显示安全锚点，并支持点击标尺发起跳转 / 暂停选点）。
    const float rulerTop=y,lanesTop=y+rulerH,lanesBottom=lanesTop+lanesH;
    const bool hoverRuler=in.seek.available && PointInRect(io.MousePos,{x0,rulerTop},{x1,lanesTop});
    double rulerPreviewMs=-1.0;
    if(hoverRuler) {
        interactiveHovered=true;
        const double rawMs=std::clamp(T(io.MousePos.x),0.0,tl.durationMs);
        const bool exact=in.seek.freeSeek && io.KeyShift;
        rulerPreviewMs=exact?rawMs:NearestAnchorMs(in.seek.anchors,rawMs);
        BeginCompactTooltip(s);
        const std::string line1=Trf(in.paused?Tx::seek_tip_queue:Tx::seek_tip_jump,{{"time",FormatTime(rulerPreviewMs)}});
        ImGui::TextUnformatted(line1.c_str());
        if(in.seek.freeSeek) ImGui::TextDisabled("%s",Tr(Tx::seek_tip_exact));
        else ImGui::TextDisabled("%s",Tr(Tx::seek_tip_snap));
        EndCompactTooltip();
        if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            out.hasSeekRequest=true;
            out.seekTargetMs=exact?rawMs:rulerPreviewMs;
            out.seekExact=exact;
        }
    }
    dl->PushClipRect({x0,rulerTop},{x1,lanesBottom},true);
    {
        double lastLabelX=-1e9,lastGridX=-1e9,lastBarX=-1e9;
        const float minBeatPx=std::round(8*s);
        ForEachGridLine(tl,view,[&](double t,bool isBar,int bar) {
            const float x=std::round(X(t));
            if(isBar) {
                if(x-lastBarX<minBeatPx) return;
                lastBarX=x;lastGridX=x;
                dl->AddLine({x,rulerTop+rulerH*0.35f},{x,lanesBottom},col.gridBar,1.0f);
                if(x-lastLabelX>=36*s) {
                    const std::string label=std::to_string(bar);
                    dl->AddText(labelFont,labelSize*0.90f,{x+std::round(3*s),rulerTop},col.textDim,label.c_str());
                    lastLabelX=x;
                }
            } else {
                if(x-lastGridX<minBeatPx) return;
                lastGridX=x;
                dl->AddLine({x,rulerTop+rulerH*0.7f},{x,lanesBottom},col.gridBeat,1.0f);
            }
        });
        if(in.seek.available && in.seek.anchors) {
            const float mkH=std::max(3.0f,std::round(4*s));
            for(const auto& a:*in.seek.anchors) {
                if(a.timeMs<view.startMs-1.0) continue;
                if(a.timeMs>view.EndMs()+1.0) break;
                const float ax=std::round(X(a.timeMs));
                if(a.kind==2) dl->AddRectFilled({ax-1,lanesTop-mkH*0.6f},{ax+1,lanesTop},col.activeBorder);
                else dl->AddTriangleFilled({ax,lanesTop-mkH},{ax+mkH*0.75f,lanesTop},{ax-mkH*0.75f,lanesTop},col.btnHoverBorder);
            }
        }
    }
    dl->PopClipRect();

    // 滚动条交互与滚轮处理。
    const bool hoverArea=in.paused && PointInRect(io.MousePos,{x0,lanesTop},{x1,lanesBottom});
    const bool hoverLabels=PointInRect(io.MousePos,{origin.x+pad,lanesTop},{x0,lanesBottom});
    const float sbX0=rightEdge-scrollBarW,sbX1=rightEdge;
    const bool hoverScroll=needScroll && PointInRect(io.MousePos,{sbX0-std::round(2*s),lanesTop},{sbX1+std::round(2*s),lanesBottom});
    const float maxScroll=std::max(0.0f,lanesFull-lanesH);
    if(needScroll) {
        const bool scrollWheel=(in.paused && (hoverLabels || hoverScroll || (hoverArea && io.KeyShift))) || (!in.paused && hoverScroll);
        if(scrollWheel && io.MouseWheel!=0) laneScroll-=io.MouseWheel*(laneH+laneGap)*2.5f;
        const float thumbH=std::max(std::round(24*s),lanesH*(lanesH/lanesFull));
        const float trackSpan=std::max(1.0f,lanesH-thumbH);
        const float thumbY=lanesTop+(maxScroll>0?laneScroll/maxScroll:0.0f)*trackSpan;
        if(hoverScroll) interactiveHovered=true;
        if(hoverScroll && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if(io.MousePos.y>=thumbY && io.MousePos.y<=thumbY+thumbH) {
                draggingScroll=true;
                scrollDragOffsetY=io.MousePos.y-thumbY;
            } else {
                const float ratio=std::clamp((io.MousePos.y-lanesTop-thumbH*0.5f)/trackSpan,0.0f,1.0f);
                laneScroll=ratio*maxScroll;
                draggingScroll=true;
                scrollDragOffsetY=thumbH*0.5f;
            }
        }
        if(draggingScroll) {
            interactiveHovered=true;
            if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)) draggingScroll=false;
            else {
                const float ratio=std::clamp((io.MousePos.y-lanesTop-scrollDragOffsetY)/trackSpan,0.0f,1.0f);
                laneScroll=ratio*maxScroll;
            }
        }
        laneScroll=std::clamp(laneScroll,0.0f,maxScroll);
    } else {
        laneScroll=0;
        draggingScroll=false;
    }

    // 轨道绘制。
    int hovered=-1;float hoveredDist=1e9f;
    bool pendingToggleChara=false,pendingToggleOther=false;
    dl->PushClipRect({origin.x,lanesTop},{rightEdge,lanesBottom},true);
    for(size_t li=0;li<lanes.size();++li) {
        const DisplayLane& dlane=lanes[li];
        const Lane& lane=*dlane.lane;
        const float ly=lanesTop+static_cast<float>(li)*(laneH+laneGap)-laneScroll;
        if(ly+laneH<lanesTop || ly>lanesBottom) continue;
        const bool hoverThisLabel=hoverLabels && io.MousePos.y>=ly && io.MousePos.y<ly+laneH;
        const bool groupHeaderHover=dlane.groupKind!=0 && hoverThisLabel;
        if(groupHeaderHover) {
            interactiveHovered=true;
            ShowCompactTextTooltip(s,dlane.groupKind==1?Tr(Tx::lane_chara_toggle_tip):Tr(Tx::lane_other_toggle_tip));
            if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if(dlane.groupKind==1) pendingToggleChara=true;
                else pendingToggleOther=true;
            }
        }
        dl->AddRectFilled({origin.x+pad,ly},{x1,ly+laneH},groupHeaderHover?col.laneHover:(li%2?col.laneB:col.laneA),0);

        // 左侧轨道名与树形指示。
        const std::string name=LaneName(lane);
        dl->PushClipRect({origin.x+pad,ly},{x0-std::round(4*s),ly+laneH},true);
        float textX=origin.x+pad+std::round(4*s);
        if(dlane.groupKind!=0) {
            DrawArrow(dl,{textX+std::round(4.5f*s),ly+laneH*0.5f},std::round(4.0f*s),dlane.groupExpanded?1:0,col.activeBorder);
            textX+=arrowIndent;
        } else if(dlane.isSubLane) {
            const float gx=origin.x+pad+std::round(8*s);
            dl->AddLine({gx,ly},{gx,ly+laneH},col.treeGuide,1.0f);
            dl->AddLine({gx,ly+laneH*0.5f},{gx+std::round(6*s),ly+laneH*0.5f},col.treeGuide,1.0f);
            const ImVec4 sc=LaneColor(lane.kind);
            dl->AddRectFilled({gx+std::round(6*s),ly+std::round(3*s)},{gx+std::round(9*s),ly+laneH-std::round(3*s)},WithAlpha(sc,0.9f),0.0f);
            textX+=subIndent;
        }
        dl->AddText(labelFont,labelSize,{textX,ly+(laneH-labelSize)*0.5f},dlane.isSubLane?col.textDim:col.text,name.c_str());
        dl->PopClipRect();

        // 分组已展开时，分组标题行不重复绘制子轨内容，避免主轨与子轨出现重复片段。
        if(dlane.groupKind!=0 && dlane.groupExpanded) continue;

        // 轨道片段：先画区间块，再画关键帧，确保合并轨上的关键帧永远不被区间底色遮挡。
        dl->PushClipRect({x0,ly},{x1,ly+laneH},true);
        const ImVec4 base=LaneColor(lane.kind);
        const bool laneHover=hoverArea && io.MousePos.y>=ly && io.MousePos.y<ly+laneH;
        const size_t firstVis=FirstVisible(lane,tl,view);
        // 第 1 遍：区间块（统一同色，不再奇偶变色或把当前区间涂深；播放头所在区间仅以清晰边框标识）。
        for(size_t k=firstVis;k<lane.clips.size();++k) {
            const int idx=lane.clips[k];
            const Clip& c=tl.clips[idx];
            if(c.startMs>view.EndMs()) break;
            if(c.instant || c.endMs<view.startMs) continue;
            float cy0=ly+1,cy1=ly+laneH-1;
            if(c.branch==1) cy1=ly+laneH*0.5f;
            if(c.branch==2) cy0=ly+laneH*0.5f;
            const bool isSel=idx==selected;
            const bool active=in.playheadMs>=c.startMs && in.playheadMs<c.endMs;
            const float ax=std::max(X(c.startMs),x0-2),bx=std::min(X(c.endMs),x1+2);
            const float rightX=std::max(bx-1,ax+1);
            dl->AddRectFilled({ax,cy0},{rightX,cy1},WithAlpha(base,active?0.88f:0.52f));
            if(active || isSel) dl->AddRect({ax,cy0},{rightX,cy1},isSel?col.selected:col.activeBorder,0,0,std::round(isSel?2*s:1.5f*s));
            const float lx=std::max(ax,x0)+std::round(3*s);
            const float clipTextRight=rightX-std::round(3*s);
            if(clipTextRight-lx>std::round(14*s) && cy1-cy0>=labelSize*0.8f) {
                const std::string* lyricText=c.opcode==op::Lyric?FindLyricText(in.lyrics,c.value):nullptr;
                std::string label=ClipLabel(c);
                if(lyricText) {
                    label+=" ";
                    label+=*lyricText;
                    dl->PushClipRect({lx,cy0},{clipTextRight,cy1},true);
                    dl->AddText(labelFont,labelSize,{lx,cy0+(cy1-cy0-labelSize)*0.5f},active?IM_COL32(255,255,255,255):col.text,label.c_str());
                    dl->PopClipRect();
                } else {
                    const float tw=labelFont->CalcTextSizeA(labelSize,FLT_MAX,0,label.c_str()).x;
                    if(bx-ax>tw+6*s) {
                        dl->AddText(labelFont,labelSize,{lx,cy0+(cy1-cy0-labelSize)*0.5f},active?IM_COL32(255,255,255,255):col.text,label.c_str());
                    }
                }
            }
            if(laneHover && io.MousePos.x>=ax && io.MousePos.x<bx && hoveredDist>2.0f) {hovered=idx;hoveredDist=2.0f;}
        }
        // 第 2 遍：关键帧菱形（画在区间之上，并按事件自身类别着色；同像素堆叠时自动剔除多余顶点数以保证缩放流畅）。
        float lastDiamondX=-1e9f,lastMarkX=-1e9f;
        for(size_t k=firstVis;k<lane.clips.size();++k) {
            const int idx=lane.clips[k];
            const Clip& c=tl.clips[idx];
            if(c.startMs>view.EndMs()) break;
            if(!c.instant) continue;
            const float x=X(c.startMs);
            if(x<x0-8 || x>x1+8) continue;
            float cy0=ly+1,cy1=ly+laneH-1;
            if(c.branch==1) cy1=ly+laneH*0.5f;
            if(c.branch==2) cy0=ly+laneH*0.5f;
            const bool isSel=idx==selected;
            const bool flash=in.playheadMs>=c.startMs && in.playheadMs<c.startMs+kFlashMs;
            const float r=std::round((cy1-cy0)*(flash?0.48f:0.34f));
            if(laneHover) {
                const float d=std::fabs(io.MousePos.x-x);
                if(d<=std::max(4.0f,r) && d<hoveredDist) {hovered=idx;hoveredDist=d;}
            }
            const bool drawDiamond=x-lastDiamondX>=std::max(3.0f,r*0.9f) || flash || isSel;
            if(!drawDiamond && x-lastMarkX<1.5f && c.endMs<=c.startMs) continue;
            const ImVec4 kc=EventColor(c.opcode,lane.kind);
            // 时长型关键帧（如 SCENE_FADE）在下方画一条细线表示持续时间。
            if(c.endMs>c.startMs) dl->AddRectFilled({x,cy1-std::round(3*s)},{X(c.endMs),cy1-1},Shade(kc,0.9f,0.65f));
            const float cy=(cy0+cy1)*0.5f;
            if(drawDiamond) {
                dl->AddQuadFilled({x,cy-r},{x+r,cy},{x,cy+r},{x-r,cy},flash?col.playhead:Shade(kc,0.85f,0.95f));
                if(isSel) dl->AddQuad({x,cy-r-2},{x+r+2,cy},{x,cy+r+2},{x-r-2,cy},col.selected,std::round(2*s));
                lastDiamondX=x;lastMarkX=x;
            } else {
                dl->AddLine({x,cy-r*0.6f},{x,cy+r*0.6f},Shade(kc,0.85f,0.8f),1.0f);
                lastMarkX=x;
            }
        }
        dl->PopClipRect();
    }
    dl->PopClipRect();

    // 可视垂直滚动条（Pearl 下 0 圆角）与上下溢出细线提示。
    if(needScroll) {
        const float thumbH=std::max(std::round(24*s),lanesH*(lanesH/lanesFull));
        const float trackSpan=std::max(1.0f,lanesH-thumbH);
        const float thumbY=lanesTop+(maxScroll>0?laneScroll/maxScroll:0.0f)*trackSpan;
        const float rad=col.isPearl?0.0f:std::round(4*s);
        dl->AddRectFilled({sbX0,lanesTop},{sbX1,lanesBottom},col.scrollTrack,rad);
        dl->AddRectFilled({sbX0+1,thumbY},{sbX1-1,thumbY+thumbH},draggingScroll?col.activeBorder:(hoverScroll?col.scrollThumbHover:col.scrollThumb),rad);
        if(laneScroll>1.0f) dl->AddLine({origin.x+pad,lanesTop},{x1,lanesTop},col.activeBorder,std::max(1.0f,std::round(1.5f*s)));
        if(laneScroll<maxScroll-1.0f) dl->AddLine({origin.x+pad,lanesBottom-1},{x1,lanesBottom-1},col.activeBorder,std::max(1.0f,std::round(1.5f*s)));
    }

    // PVSeek 悬停预览线与已选定跳转目标线（初音青，与粉色播放头区分）。
    if(in.seek.available) {
        if(rulerPreviewMs>=0.0) {
            const float rx=std::round(X(rulerPreviewMs));
            if(rx>=x0-1 && rx<=x1+1) dl->AddLine({rx,rulerTop},{rx,lanesBottom},col.btnHoverBorder,1.0f);
        }
        if(in.seek.selectedMs>=0.0) {
            const float sx=std::round(X(in.seek.selectedMs));
            if(sx>=x0-1 && sx<=x1+1) {
                const float w=std::max(2.0f,std::round(2*s));
                dl->AddRectFilled({sx-w*0.5f,rulerTop},{sx+w*0.5f,lanesBottom},col.btnHoverBorder);
                const float tri=std::round(4.5f*s);
                dl->AddTriangleFilled({sx-tri,rulerTop},{sx+tri,rulerTop},{sx,rulerTop+tri*1.2f},col.btnHoverBorder);
            }
        }
    }

    // 播放头。
    {
        const float px=std::round(X(in.playheadMs));
        if(px>=x0-1 && px<=x1+1) {
            const float w=std::max(2.0f,std::round(2*s));
            dl->AddRectFilled({px-w*0.5f,rulerTop},{px+w*0.5f,lanesBottom},col.playhead);
            const float tri=std::round(5*s);
            dl->AddTriangleFilled({px-tri,rulerTop},{px+tri,rulerTop},{px,rulerTop+tri*1.2f},col.playhead);
        }
    }

    // 暂停时的交互：悬停可读提示（带行内参数与枚举）、点选、滚轮缩放、拖动平移。
    const bool overTimeline=PointInRect(io.MousePos,origin,{origin.x+W,origin.y+totalH});
    out.wantsMouse=interactiveHovered || (in.paused && overTimeline);
    if(in.paused) {
        if(hoverArea) {
            if(io.MouseWheel!=0 && !io.KeyShift) {
                const double anchor=T(io.MousePos.x);
                const double factor=io.MouseWheel>0?0.8:1.25;
                const double len=std::clamp(view.lengthMs*factor,250.0,tl.durationMs*1.2+1000.0);
                freeWindow.startMs=anchor-(anchor-view.startMs)*(len/view.lengthMs);
                freeWindow.lengthMs=len;
                customZoomMs=len;
                freeView=true;view=freeWindow;
            }
            if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {dragging=true;dragStartMs=view.startMs;}
        }
        if(dragging) {
            if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)) dragging=false;
            else if(ImGui::IsMouseDragging(ImGuiMouseButton_Left,4*s)) {
                const float dx=ImGui::GetMouseDragDelta(ImGuiMouseButton_Left,4*s).x;
                freeWindow.lengthMs=view.lengthMs;
                freeWindow.startMs=dragStartMs-double(dx)/clipW*view.lengthMs;
                freeView=true;view=freeWindow;
            }
        }
        // 未拖动的单击：选中悬停片段，点空白处取消选中；联动 PVSeek 时双击片段快速定位跳转。
        if(hoverArea && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && io.MouseDragMaxDistanceSqr[0]<16*s*s) selected=hovered;
        if(in.seek.available && hoverArea && hovered>=0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            out.hasSeekRequest=true;
            out.seekTargetMs=tl.clips[hovered].startMs;
            out.seekExact=in.seek.freeSeek && io.KeyShift;
        }
        if(hovered>=0 && !dragging) {
            ShowClipTooltip(tl,hovered,in.lyrics,s,false,{0,0});
        } else if(in.forceHoverTooltip && selected>=0) {
            ShowClipTooltip(tl,selected,in.lyrics,s,true,{origin.x+pad+labelW+std::round(40*s),origin.y-std::round(10*s)});
        }
    }

    ImGui::End();
    out.occupiedHeight=totalH;

    // 延后到 End() 之后应用状态切换，避免同帧布局突变。
    if(pendingToggleChara) ToggleCharaExpanded();
    if(pendingToggleOther) ToggleOtherExpanded();
    if(pendingHide) Hide();

    if(in.paused && selected>=0 && settings.height!=HeightMode::Hidden) DrawDetails(in,top,top+totalH);
    return out;
}

void TimelineView::DrawDetails(const TimelineFrameInput& in,float timelineTop,float timelineBottom) {
    const Timeline& tl=*timeline;
    if(selected<0 || selected>=static_cast<int>(tl.clips.size())) return;
    const Clip& c=tl.clips[selected];
    const DscScript& script=*tl.script;
    const DscEvent& e=script.events[c.eventIndex];
    const OpcodeInfo* info=FtOpcode(e.opcode);
    const float s=in.uiScale;
    const auto* vp=ImGui::GetMainViewport();
    const float w=std::round(420*s);
    const float x=vp->Pos.x+vp->Size.x-w-std::round(12*s);
    ImGui::SetNextWindowSizeConstraints({w,0},{w,std::max(200.0f,(settings.side==DockSide::Bottom?timelineTop-vp->Pos.y:vp->Pos.y+vp->Size.y-timelineBottom)-std::round(24*s))});
    if(settings.side==DockSide::Bottom) ImGui::SetNextWindowPos({x,timelineTop-std::round(10*s)},ImGuiCond_Always,{0,1});
    else ImGui::SetNextWindowPos({x,timelineBottom+std::round(10*s)},ImGuiCond_Always,{0,0});
    std::string storage;
    const std::string title=std::string(Tr(Tx::detail_title))+"###dsc-detail";
    ImGui::Begin(diva::ThemedWindowName(title.c_str(),storage),nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings
        |ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoFocusOnAppearing);
    diva::DrawThemedWindowFrame(Tr(Tx::detail_title));
    if(const char* readable=OpcodeReadableName(e.opcode)) {
        ImGui::TextUnformatted(readable);
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)",info->name);
    } else {
        ImGui::TextUnformatted(info->name);
    }
    ImGui::Separator();
    if(ImGui::BeginTable("dsc-detail-meta",2,ImGuiTableFlags_SizingStretchProp)) {
        auto row=[](const char* k,const std::string& v){ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextDisabled("%s",k);ImGui::TableNextColumn();ImGui::TextUnformatted(v.c_str());};
        char buf[64];
        std::snprintf(buf,sizeof(buf),"%s  (%.2f ms)",FormatTime(TimeToMs(e.time)).c_str(),TimeToMs(e.time));row(Tr(Tx::detail_time),buf);
        row(Tr(Tx::detail_opcode),std::to_string(info->id));
        row(Tr(Tx::detail_event),std::to_string(e.index));
        std::snprintf(buf,sizeof(buf),"0x%X (%u)",e.byteOffset,e.byteOffset);row(Tr(Tx::detail_offset),buf);
        row(Tr(Tx::detail_branch),BranchText(e.branch));
        row(Tr(Tx::detail_chara),c.chara>=0?Trf(Tx::lane_chara_index,{{"index",std::to_string(c.chara+1)}}):std::string(Tr(Tx::detail_none)));
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::TextUnformatted(Tr(Tx::detail_params));
    if(info->status!=SemanticStatus::Implemented) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+w-std::round(40*s));
        ImGui::TextDisabled("%s",info->status==SemanticStatus::EmptyBranch?Tr(Tx::detail_empty_branch):Tr(Tx::detail_not_handled));
        ImGui::PopTextWrapPos();
    }
    if(ImGui::BeginTable("dsc-detail-params",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(Tr(Tx::detail_name));ImGui::TableSetupColumn(Tr(Tx::detail_value));ImGui::TableSetupColumn(Tr(Tx::detail_raw));
        ImGui::TableHeadersRow();
        const auto params=script.Params(e);
        for(int k=0;k<static_cast<int>(params.size());++k) {
            const ParamInfo* p=nullptr;
            for(int j=0;j<info->paramCount;++j) if(info->params[j].index==k) p=&info->params[j];
            ImGui::TableNextRow();ImGui::TableNextColumn();
            if(p) ImGui::TextUnformatted(p->name); else ImGui::TextDisabled("p%d",k);
            ImGui::TableNextColumn();
            const std::string formatted=FormatParamValue(e.opcode,p,params[k],in.lyrics);
            ImGui::TextWrapped("%s",formatted.c_str());
            ImGui::TableNextColumn();ImGui::TextDisabled("%d",params[k]);
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

}
