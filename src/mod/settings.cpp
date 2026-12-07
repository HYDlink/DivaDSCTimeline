#include "settings.h"
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace dsct {
namespace {
std::string Trim(const std::string& s) {
    size_t b=0,e=s.size();
    while(b<e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while(e>b && std::isspace(static_cast<unsigned char>(s[e-1]))) --e;
    return s.substr(b,e-b);
}
std::string Lower(std::string s) {
    for(char& c:s) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
struct KeyName {const char* name;int vk;};
const KeyName kKeys[]={
    {"left",0x25},{"up",0x26},{"right",0x27},{"down",0x28},{"home",0x24},{"end",0x23},
    {"pageup",0x21},{"pagedown",0x22},{"insert",0x2D},{"delete",0x2E},{"space",0x20},
    {"comma",0xBC},{"period",0xBE},{"minus",0xBD},{"plus",0xBB},{"lbracket",0xDB},{"rbracket",0xDD},
};
const char* kKeyDisplay[]={"Left","Up","Right","Down","Home","End","PageUp","PageDown","Insert","Delete","Space",
    "Comma","Period","Minus","Plus","LBracket","RBracket"};
int KeyNameToVk(const std::string& n) {
    for(const auto& k:kKeys) if(n==k.name) return k.vk;
    if(n.size()>=2 && n[0]=='f') {
        char* end=nullptr;const long v=std::strtol(n.c_str()+1,&end,10);
        if(end && *end==0 && v>=1 && v<=12) return 0x70+static_cast<int>(v)-1;
    }
    if(n.size()==1 && n[0]>='a' && n[0]<='z') return 'A'+(n[0]-'a');
    if(n.size()==1 && n[0]>='0' && n[0]<='9') return n[0];
    return 0;
}
bool ParseBool(const std::string& v,bool& out) {
    const auto l=Lower(v);
    if(l=="1" || l=="true" || l=="yes" || l=="on") {out=true;return true;}
    if(l=="0" || l=="false" || l=="no" || l=="off") {out=false;return true;}
    return false;
}
bool ParseFloat(const std::string& v,float lo,float hi,float& out) {
    char* end=nullptr;const double d=std::strtod(v.c_str(),&end);
    if(!end || *end!=0 || v.empty() || !(d>=lo && d<=hi)) return false;
    out=static_cast<float>(d);return true;
}
}

bool ParseHotkey(const std::string& text,Hotkey& out) {
    const auto t=Lower(Trim(text));
    if(t.empty() || t=="none") {out=Hotkey{};return true;}
    Hotkey k;std::vector<std::string> parts;std::stringstream ss(t);std::string part;
    while(std::getline(ss,part,'+')) parts.push_back(Trim(part));
    if(parts.empty()) return false;
    for(size_t i=0;i+1<parts.size();++i) {
        if(parts[i]=="ctrl" || parts[i]=="control") k.ctrl=true;
        else if(parts[i]=="shift") k.shift=true;
        else if(parts[i]=="alt") k.alt=true;
        else return false;
    }
    k.vk=KeyNameToVk(parts.back());
    if(!k.vk) return false;
    out=k;return true;
}

std::string HotkeyText(const Hotkey& key) {
    if(!key.vk) return "none";
    std::string s;
    if(key.ctrl) s+="Ctrl+";
    if(key.shift) s+="Shift+";
    if(key.alt) s+="Alt+";
    for(size_t i=0;i<std::size(kKeys);++i) if(kKeys[i].vk==key.vk) return s+kKeyDisplay[i];
    if(key.vk>=0x70 && key.vk<=0x7B) return s+"F"+std::to_string(key.vk-0x70+1);
    return s+static_cast<char>(key.vk);
}

ModSettings ParseModSettings(const std::string& iniText,std::vector<std::string>& warnings) {
    ModSettings s;
    std::stringstream ss(iniText);std::string line,section;int lineNo=0;
    while(std::getline(ss,line)) {
        ++lineNo;
        if(lineNo==1 && line.size()>=3 && static_cast<unsigned char>(line[0])==0xEF) line=line.substr(3);
        const auto t=Trim(line);
        if(t.empty() || t[0]==';' || t[0]=='#') continue;
        if(t.front()=='[' && t.back()==']') {section=Lower(Trim(t.substr(1,t.size()-2)));continue;}
        const size_t eq=t.find('=');
        if(eq==std::string::npos) {warnings.push_back("第 "+std::to_string(lineNo)+" 行缺少 =，已忽略");continue;}
        const auto key=Lower(Trim(t.substr(0,eq)));
        auto value=Trim(t.substr(eq+1));
        if(const size_t c=value.find_first_of(";#");c!=std::string::npos) value=Trim(value.substr(0,c));
        const auto lv=Lower(value);
        bool ok=true;
        if(section=="general") {
            if(key=="enabled") ok=ParseBool(value,s.enabled);
            else if(key=="language") continue;   // 由 i18n 模块读取
            else if(key=="theme") {ok=lv=="pearl" || lv=="classic";if(ok) s.theme=lv;}
            else if(key=="height") {
                if(lv=="compact") s.timeline.height=HeightMode::Compact;
                else if(lv=="expanded") s.timeline.height=HeightMode::Expanded;
                else if(lv=="hidden") s.timeline.height=HeightMode::Hidden;
                else ok=false;
            } else if(key=="side") {
                if(lv=="bottom") s.timeline.side=DockSide::Bottom;
                else if(lv=="top") s.timeline.side=DockSide::Top;
                else ok=false;
            } else if(key=="playhead") {
                if(lv=="page") s.timeline.playhead=PlayheadMode::Page;
                else if(lv=="scroll") s.timeline.playhead=PlayheadMode::Scroll;
                else ok=false;
            } else if(key=="zoom") {
                float z=0;ok=ParseFloat(value,0,static_cast<float>(kZoomLevels-1),z) && z==static_cast<int>(z);
                if(ok) s.timeline.zoom=static_cast<int>(z);
            } else if(key=="gameplay_lane") ok=ParseBool(value,s.timeline.showGameplay);
            else if(key=="opacity") ok=ParseFloat(value,0.3f,1.0f,s.timeline.opacity);
            else if(key=="ui_scale") {
                if(lv=="auto") s.uiScale=0;
                else ok=ParseFloat(value,0.5f,3.0f,s.uiScale);
            } else if(key=="ui_color_output") {ok=lv=="auto" || lv=="sdr" || lv=="hdr10" || lv=="scrgb";if(ok) s.uiColorOutput=lv;}
            else if(key=="ui_white_nits") ok=ParseFloat(value,0,10000,s.uiWhiteNits);
            else if(key=="only_when_paused") ok=ParseBool(value,s.hideWhenNotPaused);
            else if(key=="suppress_pvseek_overlay") ok=ParseBool(value,s.suppressPvSeekOverlay);
            else {warnings.push_back("未知设置 general."+key);continue;}
        } else if(section=="keys") {
            Hotkey* target=nullptr;
            if(key=="cycle_height") target=&s.cycleHeight;
            else if(key=="zoom_in") target=&s.zoomIn;
            else if(key=="zoom_out") target=&s.zoomOut;
            else if(key=="toggle_side") target=&s.toggleSide;
            else if(key=="toggle_playhead") target=&s.togglePlayhead;
            else if(key=="toggle_gameplay") target=&s.toggleGameplay;
            if(!target) {warnings.push_back("未知设置 keys."+key);continue;}
            ok=ParseHotkey(value,*target);
        } else {warnings.push_back("未知分节 ["+section+"]");continue;}
        if(!ok) warnings.push_back("设置 "+section+"."+key+" 的值非法："+value+"，保留默认");
    }
    return s;
}

namespace {
const char* HeightText(HeightMode h) {
    switch(h) {
    case HeightMode::Hidden: return "hidden";
    case HeightMode::Expanded: return "expanded";
    default: return "compact";
    }
}
const char* SideText(DockSide side) {
    return side==DockSide::Top?"top":"bottom";
}
const char* PlayheadText(PlayheadMode p) {
    return p==PlayheadMode::Scroll?"scroll":"page";
}
}

std::string UpdateTimelineSettingsIni(const std::string& iniText,const TimelineSettings& timeline) {
    const std::string nl=iniText.find("\r\n")!=std::string::npos?"\r\n":"\n";
    bool hasBom=iniText.size()>=3
        && static_cast<unsigned char>(iniText[0])==0xEF
        && static_cast<unsigned char>(iniText[1])==0xBB
        && static_cast<unsigned char>(iniText[2])==0xBF;
    const std::string body=hasBom?iniText.substr(3):iniText;

    struct Entry { const char* key; std::string val; bool written=false; };
    Entry entries[]={
        {"height",HeightText(timeline.height)},
        {"side",SideText(timeline.side)},
        {"playhead",PlayheadText(timeline.playhead)},
        {"zoom",std::to_string(timeline.zoom)},
        {"gameplay_lane",timeline.showGameplay?"1":"0"},
    };

    std::vector<std::string> lines;
    std::vector<std::string> endings;
    {
        size_t pos=0;
        while(pos<body.size()) {
            const size_t lf=body.find('\n',pos);
            if(lf==std::string::npos) {
                lines.push_back(body.substr(pos));
                endings.push_back("");
                break;
            }
            if(lf>pos && body[lf-1]=='\r') {
                lines.push_back(body.substr(pos,lf-1-pos));
                endings.push_back("\r\n");
            } else {
                lines.push_back(body.substr(pos,lf-pos));
                endings.push_back("\n");
            }
            pos=lf+1;
        }
    }

    bool sawGeneral=false;
    size_t generalInsertIdx=lines.size();
    std::string section;
    for(size_t i=0;i<lines.size();++i) {
        const std::string t=Trim(lines[i]);
        if(t.empty() || t[0]==';' || t[0]=='#') continue;
        if(t.front()=='[' && t.back()==']') {
            section=Lower(Trim(t.substr(1,t.size()-2)));
            if(section=="general") {sawGeneral=true;generalInsertIdx=i+1;}
            continue;
        }
        if(section=="general") generalInsertIdx=i+1;
        const size_t eq=lines[i].find('=');
        if(eq==std::string::npos || section!="general") continue;
        const std::string key=Lower(Trim(lines[i].substr(0,eq)));
        for(auto& e:entries) {
            if(key!=e.key) continue;
            // 保留 '=' 后的前导空白与行尾注释（';' 或 '#'）。
            size_t valStart=eq+1;
            while(valStart<lines[i].size() && (lines[i][valStart]==' ' || lines[i][valStart]=='\t')) ++valStart;
            const size_t commentPos=lines[i].find_first_of(";#",valStart);
            std::string suffix;
            if(commentPos!=std::string::npos) {
                size_t ws=commentPos;
                while(ws>valStart && (lines[i][ws-1]==' ' || lines[i][ws-1]=='\t')) --ws;
                suffix=lines[i].substr(ws);
            }
            lines[i]=lines[i].substr(0,valStart)+e.val+suffix;
            e.written=true;
            break;
        }
    }

    std::vector<std::string> missing;
    for(const auto& e:entries) if(!e.written) missing.push_back(std::string(e.key)+" = "+e.val);
    if(!missing.empty()) {
        if(!sawGeneral) {
            if(!lines.empty() && endings.back().empty()) endings.back()=nl;
            lines.push_back("[general]");
            endings.push_back(nl);
            generalInsertIdx=lines.size();
        } else if(generalInsertIdx>0 && endings[generalInsertIdx-1].empty()) {
            endings[generalInsertIdx-1]=nl;
        }
        for(size_t k=0;k<missing.size();++k) {
            lines.insert(lines.begin()+static_cast<std::ptrdiff_t>(generalInsertIdx+k),missing[k]);
            endings.insert(endings.begin()+static_cast<std::ptrdiff_t>(generalInsertIdx+k),nl);
        }
    }

    std::string out=hasBom?std::string("\xEF\xBB\xBF"):"";
    for(size_t i=0;i<lines.size();++i) out+=lines[i]+endings[i];
    return out;
}

}
