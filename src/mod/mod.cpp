// DivaDSCTimeline：DivaModLoader 插件入口。在游戏画面上以 ImGui 悬浮层显示当前 PV 的 DSC 多轨时间线，并与 PV 播放头逐帧同步。
// 只读游戏内存（地址见 game_bridge/native_layout.h），不安装函数 Hook，不写游戏内存。开发者诊断日志为中文，写入 Mod 目录。
#include "game_bridge/native_layout.h"
#include "game_bridge/pv_bridge.h"
#include "game_bridge/seek_bridge.h"
#include "mod/settings.h"
#include "timeline_ui/fonts.h"
#include "timeline_ui/timeline_view.h"
#include "dsc_core/dsc_timeline.h"
#include "i18n.h"
#include "ui_theme.h"
#include "ui_color_output.h"
#include "ui_color_profile.h"
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <share.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <sstream>
#include <thread>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

namespace {
namespace fs=std::filesystem;
using namespace dsct;

// ---------------- 日志：帧回调只入队，后台线程写盘 ----------------
class Logger {
public:
    // 参数 path 为日志文件；超过 2 MiB 时截断重写。只在 Init 中调用。
    void Open(const fs::path& path) {
        std::error_code ec;
        const bool big=fs::exists(path,ec) && fs::file_size(path,ec)>2u*1024*1024;
        file=_wfsopen(path.c_str(),big?L"wb":L"ab",_SH_DENYWR);
        if(file) std::thread([this]{Run();}).detach();
    }
    // 参数 text 为一行中文诊断；带时间戳入队，不在调用线程写盘。
    void Write(const std::string& text) {
        SYSTEMTIME t{};GetLocalTime(&t);
        char prefix[40];std::snprintf(prefix,sizeof(prefix),"%04d-%02d-%02d %02d:%02d:%02d.%03d ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
        {std::lock_guard lock(mutex);if(!file || queue.size()>1000) return;queue.push_back(prefix+text+"\n");}
        cv.notify_one();
    }
private:
    void Run() {
        for(;;) {
            std::unique_lock lock(mutex);
            cv.wait(lock,[this]{return !queue.empty();});
            auto items=std::move(queue);queue.clear();
            lock.unlock();
            for(const auto& line:items) std::fwrite(line.data(),1,line.size(),file);
            std::fflush(file);
        }
    }
    FILE* file=nullptr;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<std::string> queue;
};

// ---------------- 设置持久化：帧回调只入队，后台线程原子写回 settings.ini ----------------
class SettingsSaver {
public:
    void Start(const fs::path& iniPath,Logger* logger) {
        std::lock_guard lock(mutex);
        path=iniPath;logger_=logger;
        if(!started) {started=true;std::thread([this]{Run();}).detach();}
    }
    void Save(const TimelineSettings& s) {
        {std::lock_guard lock(mutex);if(path.empty()) return;latest=s;pending=true;}
        cv.notify_one();
    }
private:
    void Run() {
        for(;;) {
            TimelineSettings snap{};fs::path p;Logger* loggerPtr=nullptr;
            {
                std::unique_lock lock(mutex);
                cv.wait(lock,[this]{return pending;});
                snap=latest;p=path;loggerPtr=logger_;pending=false;
            }
            std::string current;
            {
                std::ifstream in(p,std::ios::binary);
                if(in) {std::stringstream ss;ss<<in.rdbuf();current=ss.str();}
            }
            const std::string updated=UpdateTimelineSettingsIni(current,snap);
            if(updated==current) continue;
            fs::path tmp=p;tmp+=L".tmp";
            bool ok=false;
            {
                std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
                if(out) {out.write(updated.data(),static_cast<std::streamsize>(updated.size()));out.flush();ok=static_cast<bool>(out);}
            }
            if(ok) ok=MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
            if(!ok) {
                std::error_code ec;fs::remove(tmp,ec);
                if(loggerPtr) {auto& log=*loggerPtr;log.Write("保存 settings.ini 失败（错误 "+std::to_string(GetLastError())+"）");}
            }
        }
    }
    std::mutex mutex;
    std::condition_variable cv;
    fs::path path;
    Logger* logger_=nullptr;
    TimelineSettings latest;
    bool pending=false;
    bool started=false;
};

struct ContextScope {
    ImGuiContext* previous;
    explicit ContextScope(ImGuiContext* context):previous(ImGui::GetCurrentContext()) {ImGui::SetCurrentContext(context);}
    ~ContextScope() {ImGui::SetCurrentContext(previous);}
};

struct ParseResult {
    uint64_t hash=0;
    std::shared_ptr<const Timeline> timeline;
    std::string error;
    double cpuMs=0;
};

LRESULT CALLBACK TimelineWndProc(HWND hwnd,UINT message,WPARAM w,LPARAM l);

struct Overlay {
    std::recursive_mutex mutex;
    Logger log;
    fs::path home,game;
    ModSettings settings;
    bool settingsLoaded=false;
    PvBridge bridge;
    SeekBridge seek;
    double lastPlayheadMs=-1.0;
    ImGuiContext* context=nullptr;
    HWND window=nullptr;
    WNDPROC previous=nullptr;
    bool chainFailed=false;
    ID3D11Device* device=nullptr;
    ID3D11DeviceContext* deviceContext=nullptr;
    bool initialized=false;
    diva::UiColorRenderer colorRenderer;
    std::string lastColorDiagnostic;
    std::future<diva::UiColorProfile> profilePending;
    diva::UiColorProfile profile;
    uint64_t nextProfileRead=0;
    float appliedScale=0;
    bool languageSynced=false;
    bool needFontRebuild=false;
    TimelineFonts fonts;
    TimelineView view;
    TimelineSettings savedTimeline;
    SettingsSaver settingsSaver;
    // DSC 跟踪
    std::vector<int32_t> snapshot;
    std::unordered_map<int,std::string> lyrics;
    bool lyricsLoaded=false;
    uint64_t nextLyricFrame=0;
    uint64_t shownHash=0,candidateHash=0,failedHash=0;
    int candidateStable=0;
    uint64_t frame=0,nextSnapshotFrame=0;
    std::future<ParseResult> parsing;
    // 输入
    std::atomic<bool> captureMouse{false};
    std::array<bool,3> swallowedButtons{};
    std::array<bool,6> hotkeyDown{};
    // 状态日志
    PvState last;
    uint64_t nextHeartbeat=0;
    int lastBufferWidth=0,lastBufferHeight=0;
};

// 进程内唯一实例；首次在加载器回调中创建，不在 DllMain 初始化业务。永不析构，避免退出时等待后台任务。
Overlay& App() {static Overlay* overlay=new Overlay;return *overlay;}

std::string Utf8(const std::wstring& w) {
    if(w.empty()) return {};
    const int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),static_cast<int>(w.size()),nullptr,0,nullptr,nullptr);
    std::string s(static_cast<size_t>(n),'\0');
    WideCharToMultiByte(CP_UTF8,0,w.c_str(),static_cast<int>(w.size()),s.data(),n,nullptr,nullptr);
    return s;
}

std::string Fixed(double v,int digits) {char b[64];std::snprintf(b,sizeof(b),"%.*f",digits,v);return b;}

bool GameIsForeground() {
    HWND fg=GetForegroundWindow();
    if(!fg) return false;
    DWORD pid=0;GetWindowThreadProcessId(fg,&pid);
    return pid==GetCurrentProcessId();
}

// 后台解析 DSC 快照；参数 words/hash/ft/modeSelectShort 为缓冲副本、哈希与原生格式规则。
ParseResult ParseSnapshot(std::vector<int32_t> words,uint64_t hash,bool ft,bool modeSelectShort) {
    ParseResult r;r.hash=hash;
    const auto start=std::chrono::steady_clock::now();
    auto script=std::make_shared<DscScript>();
    ParseOptions options;options.layout=ft?DscLayout::New:DscLayout::Old;options.modeSelectShort=modeSelectShort;
    const bool ok=ParseDsc(words.data(),words.size()*sizeof(int32_t),*script,options);
    if(!ok) r.error=script->error.empty()?"解析未完成":script->error;
    else if(script->events.empty()) r.error="DSC 缓冲为空";
    else r.timeline=BuildTimeline(script);
    r.cpuMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return r;
}

// 每 30 帧（换曲后立即）复制 DSC 缓冲并比对哈希；连续两次相同才解析，避免读到加载中途的半份数据。
void TrackDsc(Overlay& o,const PvState& s) {
    if(o.parsing.valid() && o.parsing.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
        ParseResult r=o.parsing.get();
        if(r.timeline) {
            o.view.SetTimeline(r.timeline);
            o.shownHash=r.hash;
            const bool lyricsOk=o.bridge.ReadLyrics(o.lyrics);
            o.lyricsLoaded=lyricsOk;
            const auto& sc=*r.timeline->script;
            o.log.Write("DSC 已载入：哈希 "+std::to_string(r.hash)+"，签名 0x"+[&]{char b[16];std::snprintf(b,sizeof(b),"%08X",sc.signature);return std::string(b);}()
                +"（"+(sc.hasSignature?"有":"无")+"），"+(sc.newLayout?"FT":"旧")+"参数布局，"+std::to_string(sc.events.size())+" 条指令，"
                +std::to_string(sc.consumedBytes)+" 字节，片段 "+std::to_string(r.timeline->clips.size())+"，切场 "+std::to_string(r.timeline->fieldChanges)
                +"，节拍分段 "+std::to_string(r.timeline->beats.size())+"，歌词 "+(lyricsOk?std::to_string(o.lyrics.size())+" 条":"读取失败")
                +"，时长 "+Fixed(r.timeline->durationMs/1000.0,2)+" 秒，后台解析 "+Fixed(r.cpuMs,2)+" 毫秒");
        } else {
            o.failedHash=r.hash;
            o.log.Write("DSC 解析失败（哈希 "+std::to_string(r.hash)+"）："+r.error+"；该份缓冲不再重试");
        }
    }
    if(!s.loaded || o.frame<o.nextSnapshotFrame || o.parsing.valid()) return;
    o.nextSnapshotFrame=o.frame+30;
    if(!o.bridge.SnapshotDsc(o.snapshot)) {o.log.Write("读取 DSC 缓冲失败");return;}
    const uint64_t hash=HashWords(o.snapshot.data(),o.snapshot.size());
    if(hash==o.shownHash || hash==o.failedHash) {o.candidateHash=0;return;}
    if(hash!=o.candidateHash) {o.candidateHash=hash;o.candidateStable=1;return;}
    if(++o.candidateStable<2) return;
    o.candidateHash=0;
    const bool shortMode=s.ftFormat && s.gameType>=native::kModeSelectShortTypeMin;
    o.parsing=std::async(std::launch::async,ParseSnapshot,o.snapshot,hash,s.ftFormat,shortMode);
}

// 状态变化与每 10 秒心跳写日志，便于实机核对地址是否正确。
void LogState(Overlay& o,const PvState& s) {
    if(!s.readable) {if(o.last.readable) o.log.Write("PV 状态读取失败");o.last=s;return;}
    if(s.loaded!=o.last.loaded || !o.last.readable)
        o.log.Write(std::string(s.loaded?"PV 已加载":"PV 未加载")+"：游戏类型 "+std::to_string(s.gameType)+"，DSC 格式 "+(s.ftFormat?"FT":"旧")
            +"，pv_game 时间 "+Fixed(s.timeNs/1e6,1)+" 毫秒，pv_data 时间 "+Fixed(s.dataTimeNs/1e6,1)+" 毫秒");
    if(s.loaded && s.paused!=o.last.paused)
        o.log.Write(std::string(s.paused?"原生暂停":"恢复播放")+"：PV 时间 "+Fixed(s.dataTimeNs/1e6,1)+" 毫秒");
    const auto now=GetTickCount64();
    if(s.loaded && now>=o.nextHeartbeat) {
        o.nextHeartbeat=now+10000;
        o.log.Write("心跳：pv_data 时间 "+Fixed(s.dataTimeNs/1e6,1)+" 毫秒，pv_game 时间 "+Fixed(s.timeNs/1e6,1)+" 毫秒，暂停="+std::to_string(s.paused)
            +"，视窗 "+Fixed(o.view.View().startMs,0)+"~"+Fixed(o.view.View().EndMs(),0)+" 毫秒，翻页 "+std::to_string(o.view.PageFlips())
            +"，时间线="+(o.view.GetTimeline()?"已载入":"无"));
    }
    o.last=s;
}

// 轮询热键（游戏在前台时，修饰键精确匹配，按下沿触发）。
void PollHotkeys(Overlay& o) {
    const bool fg=GameIsForeground();
    const bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetAsyncKeyState(VK_MENU)&0x8000)!=0;
    const Hotkey* keys[6]={&o.settings.cycleHeight,&o.settings.zoomIn,&o.settings.zoomOut,&o.settings.toggleSide,&o.settings.togglePlayhead,&o.settings.toggleGameplay};
    for(int i=0;i<6;++i) {
        const Hotkey& k=*keys[i];
        const bool now=fg && k.vk && (GetAsyncKeyState(k.vk)&0x8000)!=0 && ctrl==k.ctrl && shift==k.shift && alt==k.alt;
        if(now && !o.hotkeyDown[i]) {
            switch(i) {
            case 0: o.view.CycleHeight();break;
            case 1: o.view.ZoomIn();break;
            case 2: o.view.ZoomOut();break;
            case 3: o.view.ToggleSide();break;
            case 4: o.view.TogglePlayheadMode();break;
            case 5: o.view.ToggleGameplay();break;
            }
        }
        o.hotkeyDown[i]=now;
    }
}

// HDR 界面白：每秒在后台读取 Luma 配置（ReShade.ini），帧回调只检查就绪。
diva::UiWhiteDecision SyncUiWhite(Overlay& o,bool knownLuma) {
    if(o.settings.uiWhiteNits>0 || !knownLuma) return diva::ResolveUiWhite(o.settings.uiWhiteNits,{});
    if(o.profilePending.valid() && o.profilePending.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
        try {o.profile=o.profilePending.get();} catch(...) {o.profile={};}
    }
    const auto now=GetTickCount64();
    if(!o.profilePending.valid() && now>=o.nextProfileRead) {
        o.nextProfileRead=now+1000;
        const auto file=o.game/"ReShade.ini";const HWND w=o.window;
        try {o.profilePending=std::async(std::launch::async,[file,w]{return diva::ReadUiColorProfile(file,w);});} catch(...) {}
    }
    return diva::ResolveUiWhite(0,o.profile);
}

// 游戏语言可读后让 language=auto 的界面跟随游戏语言（只做一次）。
void SyncGameLanguageOnce(Overlay& o) {
    if(o.languageSynced || !o.bridge.Ready()) return;
    const auto lang=o.bridge.ReadGameLanguage();
    if(lang.empty()) return;
    o.languageSynced=true;
    const bool changed=diva::ApplyGameLanguage(o.home,lang);
    o.log.Write("游戏语言目录："+lang+"；界面语言："+diva::CurrentLocale()+(changed?"（已切换）":"（保持不变）"));
    if(changed) o.needFontRebuild=true;
}

// 参数 scale 为界面倍率；重建字体图集与样式。
void RebuildFonts(Overlay& o,float scale) {
    ImGui_ImplDX11_InvalidateDeviceObjects();
    ImGui::GetIO().Fonts->Clear();
    diva::SetUiScale(scale);
    ImGui::GetStyle()=ImGuiStyle();
    diva::ApplyUiTheme(ImGui::GetStyle());
    o.fonts=SetupTimelineFonts(scale);
    o.appliedScale=scale;
    o.needFontRebuild=false;
}

void Frame(Overlay& o,IDXGISwapChain* chain) {
    ++o.frame;
    SyncGameLanguageOnce(o);
    const PvState s=o.bridge.Read();
    LogState(o,s);
    TrackDsc(o,s);
    if(!s.loaded) {o.seek.SetOverlaySuppressed(false);o.lyrics.clear();o.lyricsLoaded=false;o.nextLyricFrame=0;o.lastPlayheadMs=-1.0;o.captureMouse=false;return;}
    if(!o.lyricsLoaded && o.frame>=o.nextLyricFrame) {
        o.nextLyricFrame=o.frame+30;
        if(o.bridge.ReadLyrics(o.lyrics)) {
            o.lyricsLoaded=true;
            o.log.Write("歌词已重新载入："+std::to_string(o.lyrics.size())+" 条");
        }
    }
    const double curMs=static_cast<double>(s.dataTimeNs)/1e6;
    if(o.lastPlayheadMs>=0.0 && std::fabs(curMs-o.lastPlayheadMs)>600.0) o.view.OnSeek();
    o.lastPlayheadMs=curMs;
    const SeekOverlayInput seekInfo=o.seek.Poll();
    PollHotkeys(o);
    auto maybeSave=[&] {
        const auto& a=o.view.settings;const auto& b=o.savedTimeline;
        if(a.height==b.height && a.side==b.side && a.playhead==b.playhead && a.zoom==b.zoom && a.showGameplay==b.showGameplay) return;
        o.savedTimeline=a;
        o.settingsSaver.Save(a);
    };
    maybeSave();
    const bool allowShow=o.view.GetTimeline() && (!o.settings.hideWhenNotPaused || s.paused);
    const bool showingTimeline=allowShow && o.view.settings.height!=HeightMode::Hidden;
    o.seek.SetOverlaySuppressed(o.settings.suppressPvSeekOverlay && showingTimeline);
    if(!allowShow) {o.captureMouse=false;return;}
    if(o.view.settings.height==HeightMode::Hidden) {
        // 隐藏态下仅当鼠标移至底端（或顶端）触发带内时才进入 ImGui 绘制拉出把手，其余帧零开销。
        bool nearEdge=false;
        if(o.window && GameIsForeground()) {
            RECT rc{};POINT pt{};
            if(GetClientRect(o.window,&rc) && rc.bottom>rc.top && rc.right>rc.left && GetCursorPos(&pt) && ScreenToClient(o.window,&pt)) {
                const float cw0=static_cast<float>(rc.right-rc.left),chh=static_cast<float>(rc.bottom-rc.top);
                const float sc=ResolveTimelineUiScale(o.settings.uiScale,cw0,chh);
                const LONG band=static_cast<LONG>(std::round(60.0f*sc));
                const bool inX=pt.x>=0 && pt.x<=(rc.right-rc.left);
                nearEdge=inX && (o.view.settings.side==DockSide::Bottom
                    ? (pt.y>=rc.bottom-band && pt.y<=rc.bottom)
                    : (pt.y>=0 && pt.y<=band));
            }
        }
        if(!nearEdge) {o.captureMouse=false;return;}
    }
    // 首帧安装窗口链头（所有 Mod 的 D3DInit 之后），仅用于暂停时把 Timeline 上的鼠标交给 ImGui。
    if(!o.previous && !o.chainFailed) {
        SetLastError(0);
        const auto old=SetWindowLongPtrW(o.window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(TimelineWndProc));
        if(!old) {o.chainFailed=true;o.log.Write("安装窗口消息链失败（错误 "+std::to_string(GetLastError())+"），暂停时无法用鼠标操作");}
        else {o.previous=reinterpret_cast<WNDPROC>(old);o.log.Write("已安装窗口消息链（保留原链）");}
    }
    ContextScope scope(o.context);
    ID3D11Texture2D* buffer=nullptr;
    if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&buffer)))) return;
    D3D11_TEXTURE2D_DESC desc{};buffer->GetDesc(&desc);
    RECT rc{};
    if(!GetClientRect(o.window,&rc) || rc.right<=rc.left || rc.bottom<=rc.top || !desc.Width || !desc.Height) {buffer->Release();return;}
    const float cw=static_cast<float>(rc.right-rc.left),chh=static_cast<float>(rc.bottom-rc.top);
    const float scale=ResolveTimelineUiScale(o.settings.uiScale,cw,chh);
    if(o.needFontRebuild || std::abs(scale-o.appliedScale)>=0.005f) RebuildFonts(o,scale);
    if(static_cast<int>(desc.Width)!=o.lastBufferWidth || static_cast<int>(desc.Height)!=o.lastBufferHeight) {
        o.lastBufferWidth=desc.Width;o.lastBufferHeight=desc.Height;
        o.log.Write("界面分辨率：客户区 "+std::to_string(static_cast<int>(cw))+"x"+std::to_string(static_cast<int>(chh))+"，后缓冲 "
            +std::to_string(desc.Width)+"x"+std::to_string(desc.Height)+"，格式 "+std::to_string(desc.Format)+"，缩放 "+Fixed(scale,2));
    }
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
    auto& io=ImGui::GetIO();
    if(io.DisplaySize.x<=0 || io.DisplaySize.y<=0) {buffer->Release();return;}
    io.DisplayFramebufferScale={desc.Width/io.DisplaySize.x,desc.Height/io.DisplaySize.y};
    ImGui::NewFrame();
    TimelineFrameInput input;
    input.playheadMs=curMs;
    input.paused=s.paused;input.uiScale=scale;input.labelFont=o.fonts.label;input.title=diva::Tr(diva::Tx::app_title);
    input.hotkeys.cycleHeight=HotkeyText(o.settings.cycleHeight);
    input.hotkeys.zoomIn=HotkeyText(o.settings.zoomIn);
    input.hotkeys.zoomOut=HotkeyText(o.settings.zoomOut);
    input.hotkeys.toggleSide=HotkeyText(o.settings.toggleSide);
    input.hotkeys.togglePlayhead=HotkeyText(o.settings.togglePlayhead);
    input.hotkeys.toggleGameplay=HotkeyText(o.settings.toggleGameplay);
    input.seek=seekInfo;
    input.lyrics=o.lyrics.empty()?nullptr:&o.lyrics;
    const auto result=o.view.Draw(input);
    maybeSave();
    if(result.hasSeekRequest && o.seek.Attached()) {
        const int32_t seekRc=o.seek.RequestSeek(result.seekTargetMs,result.seekExact);
        o.log.Write("请求 PVSeek 跳转：目标 "+Fixed(result.seekTargetMs,1)+" 毫秒，精确="+std::to_string(result.seekExact)+"，结果="+std::to_string(seekRc));
        if(seekRc==PVSEEK_OK) o.view.OnSeek();
    }
    ImGui::Render();
    o.captureMouse=result.wantsMouse || (s.paused && io.WantCaptureMouse);

    ID3D11RenderTargetView* target=nullptr;
    o.device->CreateRenderTargetView(buffer,nullptr,&target);
    if(target) {
        const bool knownLuma=diva::HasKnownDivaLuma();
        const auto output=diva::ResolveUiColorOutput(o.settings.uiColorOutput,desc.Format,knownLuma);
        const auto white=output==diva::UiColorOutput::Legacy?diva::UiWhiteDecision{}:SyncUiWhite(o,knownLuma);
        HRESULT hr=S_OK;
        if(output==diva::UiColorOutput::Legacy) {
            o.colorRenderer.Reset();
            ID3D11RenderTargetView* prevTargets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};ID3D11DepthStencilView* depth=nullptr;
            o.deviceContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,prevTargets,&depth);
            o.deviceContext->OMSetRenderTargets(1,&target,nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            o.deviceContext->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,prevTargets,depth);
            for(auto* rt:prevTargets) if(rt) rt->Release();
            if(depth) depth->Release();
        } else {
            hr=o.colorRenderer.Render(o.device,o.deviceContext,buffer,target,ImGui::GetDrawData(),output,white.nits);
        }
        const auto diag=std::string("界面色彩：")+diva::UiColorOutputName(output)+"；配置="+o.settings.uiColorOutput+"；后缓冲格式="+std::to_string(desc.Format)
            +"；已知 Luma="+(knownLuma?"是":"否")+"；界面白 "+Fixed(white.nits,0)+" 尼特（"+white.source+"）；结果="+std::to_string(hr);
        if(diag!=o.lastColorDiagnostic) {o.lastColorDiagnostic=diag;o.log.Write(diag);}
        target->Release();
    }
    buffer->Release();
}

bool IsButtonDown(UINT m,int& b) {
    switch(m) {
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: b=0;return true;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: b=1;return true;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: b=2;return true;
    default: return false;
    }
}
bool IsButtonUp(UINT m,int& b) {
    switch(m) {
    case WM_LBUTTONUP: b=0;return true;
    case WM_RBUTTONUP: b=1;return true;
    case WM_MBUTTONUP: b=2;return true;
    default: return false;
    }
}

// 鼠标消息总是告知 ImGui；仅当暂停且鼠标位于 Timeline 上时吞掉，不交给游戏。其余消息原样交给原窗口链。
LRESULT CALLBACK TimelineWndProc(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    auto& o=App();
    WNDPROC previous=nullptr;
    {
        std::lock_guard lock(o.mutex);
        previous=o.previous;
        const bool mouse=(message>=WM_MOUSEFIRST && message<=WM_MOUSELAST) || message==WM_MOUSELEAVE;
        if(o.initialized && o.context && (mouse || message==WM_KILLFOCUS || message==WM_SETFOCUS)) {
            ContextScope scope(o.context);
            ImGui_ImplWin32_WndProcHandler(hwnd,message,w,l);
        }
        int b=0;
        if(mouse && o.captureMouse.load()) {
            if(IsButtonDown(message,b)) {o.swallowedButtons[b]=true;return 0;}
            if(IsButtonUp(message,b) && o.swallowedButtons[b]) {o.swallowedButtons[b]=false;return 0;}
            if(message==WM_MOUSEWHEEL || message==WM_MOUSEHWHEEL || message==WM_MOUSEMOVE) return 0;
        } else if(IsButtonUp(message,b) && o.swallowedButtons[b]) {o.swallowedButtons[b]=false;return 0;}
        if(message==WM_KILLFOCUS) {o.swallowedButtons.fill(false);o.captureMouse=false;}
    }
    return previous?CallWindowProcW(previous,hwnd,message,w,l):DefWindowProcW(hwnd,message,w,l);
}

std::string ReadText(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);std::stringstream ss;ss<<in.rdbuf();return ss.str();
}

}

extern "C" {
// DML 初始化：解析路径、读取设置与语言、打开日志、创建 ImGui 上下文（不建字体）。
__declspec(dllexport) void Init() {
    auto& o=App();
    std::lock_guard lock(o.mutex);
    HMODULE self=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&Init),&self);
    wchar_t path[32768]{};GetModuleFileNameW(self,path,32768);
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
    o.home=fs::path(path).parent_path();o.game=fs::path(exe).parent_path();
    o.log.Open(o.home/"DivaDSCTimeline.log");
    diva::InitLocale(o.home);
    for(const auto& line:diva::LocaleDiagnostics()) o.log.Write(line);
    std::vector<std::string> warnings;
    o.settings=ParseModSettings(ReadText(o.home/"settings.ini"),warnings);
    for(const auto& w:warnings) o.log.Write("设置："+w);
    if(const auto theme=diva::ParseUiTheme(o.settings.theme)) diva::SetUiTheme(*theme);
    o.view.settings=o.settings.timeline;
    o.savedTimeline=o.view.settings;
    o.settingsSaver.Start(o.home/"settings.ini",&o.log);
    if(o.settings.timeline.height==HeightMode::Expanded) {o.view.SetCharaExpanded(true);o.view.SetOtherExpanded(true);}
    auto* old=ImGui::GetCurrentContext();
    o.context=ImGui::CreateContext();
    ImGui::SetCurrentContext(o.context);
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;
    io.ConfigFlags|=ImGuiConfigFlags_NoMouseCursorChange;
    ImGui::SetCurrentContext(old);
    o.log.Write("DivaDSCTimeline 初始化：进程 "+std::to_string(GetCurrentProcessId())+"，语言 "+diva::CurrentLocale()+"，主题 "+o.settings.theme
        +"，启用="+std::to_string(o.settings.enabled)+"；热键：高度 "+HotkeyText(o.settings.cycleHeight)+"，放大 "+HotkeyText(o.settings.zoomIn)
        +"，缩小 "+HotkeyText(o.settings.zoomOut)+"，上/下 "+HotkeyText(o.settings.toggleSide)+"，播放头 "+HotkeyText(o.settings.togglePlayhead)
        +"，玩法轨 "+HotkeyText(o.settings.toggleGameplay));
}
// 所有 Mod 完成 Init 后核对宿主构建与原生 DSC 定义表。
__declspec(dllexport) void PostInit() {
    auto& o=App();
    std::lock_guard lock(o.mutex);
    std::string diag;
    o.bridge.Initialize(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)),diag);
    o.log.Write(diag);
    if(!o.bridge.Ready()) return;
    const auto diffs=o.bridge.CompareOpcodeTable();
    if(diffs.empty()) o.log.Write("原生 DSC 定义表 107 项与 ReDIVA 表一致（编号、旧/新参数个数、名称）");
    else {o.log.Write("原生 DSC 定义表与 ReDIVA 表有 "+std::to_string(diffs.size())+" 项不一致：");for(const auto& d:diffs) o.log.Write("  "+d);}
    std::string seekDiag;
    o.seek.Attach(seekDiag);
    o.log.Write(seekDiag);
}
// DML 图形初始化：绑定加载器提供的 DX11 设备。
__declspec(dllexport) void D3DInit(IDXGISwapChain* chain,ID3D11Device* device,ID3D11DeviceContext* context) {
    auto& o=App();
    std::lock_guard lock(o.mutex);
    if(!o.context || !chain || o.initialized) return;
    DXGI_SWAP_CHAIN_DESC desc{};
    if(FAILED(chain->GetDesc(&desc))) {o.log.Write("读取交换链描述失败");return;}
    ContextScope scope(o.context);
    o.window=desc.OutputWindow;o.device=device;o.deviceContext=context;
    if(!ImGui_ImplWin32_Init(o.window)) {o.log.Write("ImGui Win32 后端初始化失败");return;}
    if(!ImGui_ImplDX11_Init(device,context)) {ImGui_ImplWin32_Shutdown();o.log.Write("ImGui DX11 后端初始化失败");return;}
    o.initialized=true;
    // 字体在游戏启动时建好（读 %WINDIR%\Fonts），避免进入 PV 时首帧卡顿；之后仅在分辨率改变缩放时重建。
    RECT rc{};
    const bool hasRect=GetClientRect(o.window,&rc) && rc.right>rc.left && rc.bottom>rc.top;
    const float clientW=hasRect?static_cast<float>(rc.right-rc.left):static_cast<float>(desc.BufferDesc.Width);
    const float clientH=hasRect?static_cast<float>(rc.bottom-rc.top):static_cast<float>(desc.BufferDesc.Height);
    RebuildFonts(o,ResolveTimelineUiScale(o.settings.uiScale,clientW,clientH));
    o.log.Write("图形初始化完成：后缓冲 "+std::to_string(desc.BufferDesc.Width)+"x"+std::to_string(desc.BufferDesc.Height)+"，格式 "+std::to_string(desc.BufferDesc.Format));
}
// DML 每帧回调：只读少量游戏内存并绘制；不阻塞、不读写文件。
__declspec(dllexport) void OnFrame(IDXGISwapChain* chain) {
    auto& o=App();
    std::lock_guard lock(o.mutex);
    if(!o.initialized || !o.bridge.Ready() || !o.settings.enabled || !chain) return;
    Frame(o,chain);
}
// DML 尺寸回调：本插件不持有后缓冲引用。
__declspec(dllexport) void OnResize(IDXGISwapChain* chain) {(void)chain;}
}
