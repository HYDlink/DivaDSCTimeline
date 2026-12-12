// 插件设置解析验收：默认值、发行版 settings.ini 全部合法、非法值保留默认并告警。
#include "mod/settings.h"
#include "i18n.h"
#include <filesystem>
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
        TimelineSettings changed=r.timeline;
        changed.height=HeightMode::Hidden;
        changed.side=DockSide::Top;
        changed.playhead=PlayheadMode::Scroll;
        changed.zoom=4;
        changed.showGameplay=true;
        const std::string updated=UpdateTimelineSettingsIni(ss.str(),changed);
        w.clear();
        const auto r2=ParseModSettings(updated,w);
        Check(w.empty(),"updated release settings.ini parses without warnings");
        Check(r2.timeline.height==HeightMode::Hidden && r2.timeline.side==DockSide::Top
            && r2.timeline.playhead==PlayheadMode::Scroll && r2.timeline.zoom==4 && r2.timeline.showGameplay,"updated timeline settings round-trip");
        Check(r2.theme==r.theme && r2.enabled==r.enabled && HotkeyText(r2.cycleHeight)==HotkeyText(r.cycleHeight),"unrelated settings preserved");
        Check(updated.find("; 初始高度：")!=std::string::npos && updated.find("\nlanguage=auto")!=std::string::npos,"comments and language line preserved");
    }
    {
        const std::string bomCrlf="\xEF\xBB\xBF[general]\r\nheight = compact ; inline comment\r\ntheme = classic\r\n[keys]\r\ncycle_height = F8\r\n";
        TimelineSettings t;t.height=HeightMode::Hidden;t.side=DockSide::Top;t.playhead=PlayheadMode::Scroll;t.zoom=1;t.showGameplay=true;
        const std::string out=UpdateTimelineSettingsIni(bomCrlf,t);
        Check(out.rfind("\xEF\xBB\xBF",0)==0,"BOM preserved");
        Check(out.find("height = hidden ; inline comment\r\n")!=std::string::npos,"inline comment and CRLF preserved");
        w.clear();
        const auto p=ParseModSettings(out,w);
        Check(w.empty() && p.timeline.height==HeightMode::Hidden && p.timeline.side==DockSide::Top
            && p.timeline.playhead==PlayheadMode::Scroll && p.timeline.zoom==1 && p.timeline.showGameplay
            && p.theme=="classic" && HotkeyText(p.cycleHeight)=="F8","missing keys inserted and round-tripped");
    }
    {
        namespace fs=std::filesystem;
        const fs::path tmpDir=fs::temp_directory_path()/"diva_dsct_i18n_test";
        std::error_code ec;fs::remove_all(tmpDir,ec);fs::create_directories(tmpDir,ec);
        {std::ofstream out(tmpDir/"settings.ini",std::ios::binary);out<<"[general]\nlanguage = auto ; follow game\n";}
        diva::InitLocale(tmpDir,"zh-CN");
        Check(diva::CurrentLocale()=="zh-CN" && std::string(diva::Tr(diva::Tx::app_title))=="DSC 时间轴","i18n init zh-CN");
        Check(diva::ApplyGameLanguage(tmpDir,"en") && diva::CurrentLocale()=="en" && std::string(diva::Tr(diva::Tx::app_title))=="DSC Timeline","i18n game en");
        Check(diva::ApplyGameLanguage(tmpDir,"jp") && diva::CurrentLocale()=="ja" && std::string(diva::Tr(diva::Tx::app_title))=="DSC タイムライン","i18n game jp->ja");
        Check(diva::ApplyGameLanguage(tmpDir,"tw") && diva::CurrentLocale()=="zh-CN","i18n game tw->zh-CN");
        {std::ofstream out(tmpDir/"settings.ini",std::ios::binary);out<<"[general]\nlanguage = en ; explicit\n";}
        diva::InitLocale(tmpDir);
        Check(diva::CurrentLocale()=="en" && !diva::ApplyGameLanguage(tmpDir,"jp") && diva::CurrentLocale()=="en","i18n explicit language with spaces respected");
        fs::remove_all(tmpDir,ec);
    }
    std::printf("%s (%d failures)\n",failures?"FAILED":"OK",failures);
    return failures?1:0;
}
