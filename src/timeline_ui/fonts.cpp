#include "fonts.h"
#include "i18n.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

namespace dsct {
namespace fs=std::filesystem;

namespace {
std::string Utf8(const std::wstring& text) {
    if(text.empty()) return {};
    const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
    std::string out(n,'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),n,nullptr,nullptr);
    return out;
}
}

float ResolveTimelineUiScale(float configuredScale,float width,float height) {
    if(std::isfinite(configuredScale) && configuredScale>0.0f) return std::clamp(configuredScale,0.75f,3.0f);
    if(!std::isfinite(width) || !std::isfinite(height) || width<=0.0f || height<=0.0f) return 1.0f;
    const float raw=std::min(width/1920.0f,height/1080.0f);
    // 温和幂次曲线：1080p=1.00，2K≈1.25，4K≈1.70（比纯线性更精致）；小窗下限 0.85 防变蚂蚁字。
    const float curved=raw>=1.0f?std::pow(raw,0.78f):std::max(0.85f,std::pow(raw,0.65f));
    return std::clamp(std::round(curved*20.0f)/20.0f,0.85f,2.50f);
}

TimelineFonts SetupTimelineFonts(float scale) {
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;
    io.ConfigFlags|=ImGuiConfigFlags_NoMouseCursorChange;
    static ImVector<ImWchar> ranges;
    ranges.clear();
    {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        builder.AddRanges(io.Fonts->GetGlyphRangesJapanese());
        builder.AddRanges(io.Fonts->GetGlyphRangesChineseFull());
        builder.AddText("★☆·—↑↓←→…#°×♪♫「」『』");
        for(int i=0;i<diva::kTxCount;++i) builder.AddText(diva::Tr(static_cast<diva::Tx>(i)));
        builder.BuildRanges(&ranges);
    }
    wchar_t windows[MAX_PATH]{};GetWindowsDirectoryW(windows,MAX_PATH);
    const auto fonts=fs::path(windows)/"Fonts";
    const auto yahei=fonts/"msyh.ttc";
    const bool chinese=diva::CurrentLocale()=="zh-CN";
    const std::vector<fs::path> candidates=chinese?std::vector<fs::path>{yahei,fonts/"YuGothM.ttc",fonts/"meiryo.ttc"}
                                                  :std::vector<fs::path>{fonts/"YuGothM.ttc",fonts/"meiryo.ttc",yahei};
    const auto primary=std::find_if(candidates.begin(),candidates.end(),[](const fs::path& p){return fs::exists(p);});
    auto add=[&](float px)->ImFont* {
        if(primary==candidates.end()) {ImFontConfig c;c.SizePixels=px;return io.Fonts->AddFontDefault(&c);}
        ImFontConfig config;
        // 高分屏字号 >= 24px 时关闭水平过采样（对齐 DivaInGameSearch），大幅降低图集显存与重建耗时。
        if(px>=24.0f) config.OversampleH=1;
        ImFont* font=io.Fonts->AddFontFromFileTTF(Utf8(primary->wstring()).c_str(),px,&config,ranges.Data);
        if(!chinese && *primary!=yahei && fs::exists(yahei)) {
            ImFontConfig merge;merge.MergeMode=true;
            if(px>=24.0f) merge.OversampleH=1;
            io.Fonts->AddFontFromFileTTF(Utf8(yahei.wstring()).c_str(),px,&merge,ranges.Data);
        }
        return font;
    };
    TimelineFonts out;
    // 1080p 基准：正文 20px、轨道与标签 17px；小窗强制像素下限 18px / 15px，确保中文始终清晰可读。
    out.text=add(std::clamp(std::round(20.0f*scale),18.0f,72.0f));
    out.label=add(std::clamp(std::round(17.0f*scale),15.0f,56.0f));
    io.FontDefault=out.text;
    return out;
}

}
