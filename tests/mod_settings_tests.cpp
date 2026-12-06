// 插件设置解析验收：默认值、发行版 settings.ini 全部合法、非法值保留默认并告警。
#include "mod/settings.h"
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace dsct;
namespace {
int failures=0;
void Check(bool ok,const char* what) {if(!ok) {++failures;std::printf("FAIL: %s\n",what);}}
}

int main(int argc,char** argv) {
    std::vector<std::string> w;
    const auto d=ParseModSettings("",w);
    Check(w.empty() && d.enabled && d.timeline.height==HeightMode::Compact && d.timeline.zoom==kDefaultZoom,"defaults");
    Check(HotkeyText(d.cycleHeight)=="Ctrl+T" && HotkeyText(d.zoomIn)=="Ctrl+PageUp" && HotkeyText(d.toggleGameplay)=="Ctrl+Shift+N","default hotkeys");
    Hotkey k;
    Check(ParseHotkey("Alt+F7",k) && k.alt && !k.ctrl && k.vk==0x76 && HotkeyText(k)=="Alt+F7","Alt+F7");
    Check(ParseHotkey("none",k) && k.vk==0,"none");
    Check(!ParseHotkey("Ctrl+Nope",k) && !ParseHotkey("Meta+T",k),"invalid hotkeys rejected");
    w.clear();
    const auto s=ParseModSettings("\xEF\xBB\xBF[general]\nheight = expanded ; c\nside=top\nzoom=4\nzoom=9\nopacity=2\ntheme=classic\nfoo=1\n[keys]\nzoom_in = F9\ncycle_height = Ctrl+Q+Z\n[bad]\nx=1\n",w);
    Check(s.timeline.height==HeightMode::Expanded && s.timeline.side==DockSide::Top && s.timeline.zoom==4 && s.theme=="classic","valid values");
    Check(s.timeline.opacity==0.88f && s.zoomIn.vk==0x78 && HotkeyText(s.cycleHeight)=="Ctrl+T","invalid values keep defaults");
    Check(w.size()==5,"five warnings (zoom, opacity, foo, cycle_height, [bad])");
    if(argc>1) {
        std::ifstream in(argv[1],std::ios::binary);std::stringstream ss;ss<<in.rdbuf();
        w.clear();
        const auto r=ParseModSettings(ss.str(),w);
        for(const auto& x:w) std::printf("release settings warning: %s\n",x.c_str());
        Check(!ss.str().empty() && w.empty(),"release settings.ini parses without warnings");
        Check(ss.str().find("\nlanguage=auto")!=std::string::npos,"language line has no spaces (i18n reader)");
        Check(r.timeline.height==HeightMode::Compact && r.timeline.zoom==kDefaultZoom,"release defaults match code defaults");
    }
    std::printf("%s (%d failures)\n",failures?"FAILED":"OK",failures);
    return failures?1:0;
}
