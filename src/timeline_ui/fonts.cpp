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

TimelineFonts SetupTimelineFonts(float scale) {
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;
    io.ConfigFlags|=ImGuiConfigFlags_NoMouseCursorChange;
    static ImVector<ImWchar> ranges;
    ranges.clear();
    {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        builder.AddText("★☆·—↑↓←→…#°×");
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
        ImFont* font=io.Fonts->AddFontFromFileTTF(Utf8(primary->wstring()).c_str(),px,&config,ranges.Data);
        if(!chinese && *primary!=yahei && fs::exists(yahei)) {
            ImFontConfig merge;merge.MergeMode=true;
            io.Fonts->AddFontFromFileTTF(Utf8(yahei.wstring()).c_str(),px,&merge,ranges.Data);
        }
        return font;
    };
    TimelineFonts out;
    out.text=add(std::clamp(std::round(17.0f*scale),12.0f,64.0f));
    out.label=add(std::clamp(std::round(13.0f*scale),10.0f,48.0f));
    io.FontDefault=out.text;
    return out;
}

}
