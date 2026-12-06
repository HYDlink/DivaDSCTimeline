// DivaDSCTimelinePreview：离线加载 .dsc，用与游戏内相同的 Timeline 组件模拟播放。
// --smoke 模式使用 WARP 离屏渲染并保存截图，SSH 会话（会话 0）中也能运行；结果不代表实机通过。
#include "dsc_core/dsc_format.h"
#include "dsc_core/dsc_timeline.h"
#include "i18n.h"
#include "timeline_ui/fonts.h"
#include "timeline_ui/timeline_view.h"
#include "ui_theme.h"
#include <Windows.h>
#include <d3d11.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <shellapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;

namespace {

// 离屏交换链：只用一张纹理充当后缓冲，供无可见桌面的会话与自动截图使用（同 DivaInGameSearch SearchPreview）。
class OffscreenSwapChain final : public IDXGISwapChain {
public:
    OffscreenSwapChain(ID3D11Device* device,HWND window,UINT width,UINT height):device(device),window(window) {Resize(width,height);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,void** object) override {
        if(!object) return E_POINTER;
        if(riid==__uuidof(IUnknown) || riid==__uuidof(IDXGIObject) || riid==__uuidof(IDXGIDeviceSubObject) || riid==__uuidof(IDXGISwapChain)) {*object=this;AddRef();return S_OK;}
        *object=nullptr;return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++references;}
    ULONG STDMETHODCALLTYPE Release() override {const ULONG left=--references;if(!left) delete this;return left;}
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,UINT,const void*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID,const IUnknown*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,UINT*,void*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetParent(REFIID,void**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID riid,void** object) override {return device->QueryInterface(riid,object);}
    HRESULT STDMETHODCALLTYPE Present(UINT,UINT) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE GetBuffer(UINT index,REFIID riid,void** surface) override {return index?DXGI_ERROR_INVALID_CALL:buffer->QueryInterface(riid,surface);}
    HRESULT STDMETHODCALLTYPE SetFullscreenState(BOOL,IDXGIOutput*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFullscreenState(BOOL* fullscreen,IDXGIOutput** target) override {if(fullscreen)*fullscreen=FALSE;if(target)*target=nullptr;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC* desc) override {
        if(!desc) return E_POINTER;
        D3D11_TEXTURE2D_DESC texture{};buffer->GetDesc(&texture);*desc={};
        desc->BufferDesc.Width=texture.Width;desc->BufferDesc.Height=texture.Height;desc->BufferDesc.Format=texture.Format;
        desc->SampleDesc.Count=1;desc->BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc->BufferCount=1;desc->OutputWindow=window;desc->Windowed=TRUE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT,UINT width,UINT height,DXGI_FORMAT,UINT) override {
        D3D11_TEXTURE2D_DESC texture{};buffer->GetDesc(&texture);
        return Resize(width?width:texture.Width,height?height:texture.Height);
    }
    HRESULT STDMETHODCALLTYPE ResizeTarget(const DXGI_MODE_DESC*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetContainingOutput(IDXGIOutput**) override {return DXGI_ERROR_UNSUPPORTED;}
    HRESULT STDMETHODCALLTYPE GetFrameStatistics(DXGI_FRAME_STATISTICS*) override {return DXGI_ERROR_UNSUPPORTED;}
    HRESULT STDMETHODCALLTYPE GetLastPresentCount(UINT* count) override {if(count)*count=0;return S_OK;}
private:
    HRESULT Resize(UINT width,UINT height) {
        D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        buffer.Reset();return device->CreateTexture2D(&desc,nullptr,&buffer);
    }
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11Texture2D> buffer;
    HWND window;
    ULONG references=1;
};

// 保存 DX11 后缓冲为 PNG；参数 chain/device/context/path 为图形对象和输出文件。
bool Screenshot(IDXGISwapChain* chain,ID3D11Device* device,ID3D11DeviceContext* context,const fs::path& path) {
    ComPtr<ID3D11Texture2D> back,staging;
    if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&back)))) return false;
    D3D11_TEXTURE2D_DESC desc{};back->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&staging))) return false;
    context->CopyResource(staging.Get(),back.Get());D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICStream> stream;ComPtr<IWICBitmapFrameEncode> frame;
    HRESULT hr=CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
    if(SUCCEEDED(hr)) hr=factory->CreateStream(&stream);
    if(SUCCEEDED(hr)) hr=stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE);
    if(SUCCEEDED(hr)) hr=factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);
    if(SUCCEEDED(hr)) hr=encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);
    if(SUCCEEDED(hr)) hr=encoder->CreateNewFrame(&frame,nullptr);
    if(SUCCEEDED(hr)) hr=frame->Initialize(nullptr);
    if(SUCCEEDED(hr)) hr=frame->SetSize(desc.Width,desc.Height);
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppRGBA;
    if(SUCCEEDED(hr)) hr=frame->SetPixelFormat(&format);
    std::vector<BYTE> pixels;BYTE* data=static_cast<BYTE*>(mapped.pData);
    // PNG 编码器可能协商为 BGRA，按实际格式转换，避免红蓝互换。
    if(format==GUID_WICPixelFormat32bppBGRA) {
        pixels.resize(static_cast<size_t>(mapped.RowPitch)*desc.Height);memcpy(pixels.data(),data,pixels.size());
        for(UINT y=0;y<desc.Height;++y) for(UINT x=0;x<desc.Width;++x) std::swap(pixels[static_cast<size_t>(y)*mapped.RowPitch+x*4],pixels[static_cast<size_t>(y)*mapped.RowPitch+x*4+2]);
        data=pixels.data();
    }
    if(SUCCEEDED(hr)) hr=frame->WritePixels(desc.Height,mapped.RowPitch,mapped.RowPitch*desc.Height,data);
    if(SUCCEEDED(hr)) hr=frame->Commit();
    if(SUCCEEDED(hr)) hr=encoder->Commit();
    context->Unmap(staging.Get(),0);return SUCCEEDED(hr);
}

std::string Utf8(const std::wstring& text) {
    if(text.empty()) return {};
    const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
    std::string out(n,'\0');WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),n,nullptr,nullptr);
    return out;
}

std::wstring Wide(const std::string& text) {
    if(text.empty()) return {};
    const int n=MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0);
    std::wstring out(n,L'\0');MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),n);
    return out;
}

std::string FormatDuration(double ms) {
    const long long s=static_cast<long long>(ms/1000.0);
    char buf[32];std::snprintf(buf,sizeof(buf),"%lld:%02lld",s/60,s%60);return buf;
}

LRESULT CALLBACK PreviewWindow(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    if(ImGui_ImplWin32_WndProcHandler(hwnd,message,w,l)) return 1;
    if(message==WM_DESTROY) {PostQuitMessage(0);return 0;}
    return DefWindowProcW(hwnd,message,w,l);
}

struct Options {
    fs::path dsc,output,json,home;
    bool smoke=false,paused=false,gameplay=false,expandChara=false,pullTab=false,hoverTooltip=false;
    double timeMs=0,playMs=0;
    int width=1920,height=1080,zoom=dsct::kDefaultZoom,selectEvent=-1;
    std::string language,theme,selectOpcode;
    dsct::HeightMode mode=dsct::HeightMode::Compact;
    dsct::DockSide side=dsct::DockSide::Bottom;
    dsct::PlayheadMode playhead=dsct::PlayheadMode::Page;
};

Options ParseArgs() {
    Options o;
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);o.home=fs::path(exe).parent_path();
    o.output=fs::current_path()/"artifacts/preview.png";
    for(int i=1;i<argc;++i) {
        const std::wstring a=argv[i];
        auto next=[&]()->std::wstring{return i+1<argc?argv[++i]:L"";};
        if(a==L"--dsc") o.dsc=next();
        else if(a==L"--smoke") o.smoke=true;
        else if(a==L"--paused") o.paused=true;
        else if(a==L"--gameplay") o.gameplay=true;
        else if(a==L"--expand-chara") o.expandChara=true;
        else if(a==L"--pull-tab") o.pullTab=true;
        else if(a==L"--hover-tooltip") o.hoverTooltip=true;
        else if(a==L"--time") o.timeMs=_wtof(next().c_str());
        else if(a==L"--play") o.playMs=_wtof(next().c_str());
        else if(a==L"--output") o.output=next();
        else if(a==L"--json") o.json=next();
        else if(a==L"--language") o.language=Utf8(next());
        else if(a==L"--theme") o.theme=Utf8(next());
        else if(a==L"--zoom") o.zoom=std::clamp(_wtoi(next().c_str()),0,dsct::kZoomLevels-1);
        else if(a==L"--select-event") o.selectEvent=_wtoi(next().c_str());
        else if(a==L"--select-opcode") o.selectOpcode=Utf8(next());
        else if(a==L"--mode") {const auto v=next();o.mode=v==L"expanded"?dsct::HeightMode::Expanded:v==L"hidden"?dsct::HeightMode::Hidden:dsct::HeightMode::Compact;}
        else if(a==L"--side") o.side=next()==L"top"?dsct::DockSide::Top:dsct::DockSide::Bottom;
        else if(a==L"--playhead") o.playhead=next()==L"scroll"?dsct::PlayheadMode::Scroll:dsct::PlayheadMode::Page;
        else if(a==L"--size") {
            const std::wstring v=next();const auto x=v.find_first_of(L"xX");
            if(x!=std::wstring::npos) {o.width=std::clamp(_wtoi(v.substr(0,x).c_str()),640,7680);o.height=std::clamp(_wtoi(v.substr(x+1).c_str()),480,4320);}
        }
    }
    LocalFree(argv);
    return o;
}

// 参数 timeline/o 为时间线与选项；按 --select-event / --select-opcode 找到要选中的片段，找不到返回 -1。
int FindSelection(const dsct::Timeline& tl,const Options& o) {
    for(int i=0;i<static_cast<int>(tl.clips.size());++i) {
        const auto& c=tl.clips[i];
        if(o.selectEvent>=0 && c.eventIndex==o.selectEvent) return i;
        if(!o.selectOpcode.empty() && o.selectOpcode==dsct::FtOpcode(c.opcode)->name && c.startMs>=o.timeMs-1) return i;
    }
    return -1;
}
}

// 离线预览辅助：若同资产目录下存在 ../pv_db.txt，按文件名 pv_NNN 提取对应歌词表。
std::unordered_map<int,std::string> LoadOfflineLyrics(const fs::path& dscPath) {
    std::unordered_map<int,std::string> out;
    const std::string stem=Utf8(dscPath.stem().wstring());
    if(stem.size()<6 || stem.rfind("pv_",0)!=0) return out;
    const size_t us=stem.find('_',3);
    const std::string prefix=stem.substr(0,us==std::string::npos?stem.size():us)+".lyric.";
    const fs::path db=dscPath.parent_path().parent_path()/"pv_db.txt";
    std::ifstream in(db,std::ios::binary);
    if(!in) return out;
    std::string line;
    while(std::getline(in,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.rfind(prefix,0)!=0) continue;
        const size_t eq=line.find('=',prefix.size());
        if(eq==std::string::npos) continue;
        const int idx=std::atoi(line.substr(prefix.size(),eq-prefix.size()).c_str());
        const std::string text=line.substr(eq+1);
        if(idx>0 && !text.empty()) out[idx]=text;
    }
    return out;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    const Options o=ParseArgs();
    diva::InitLocale(o.home,o.language);
    if(const auto theme=diva::ParseUiTheme(o.theme.empty()?"pearl":o.theme)) diva::SetUiTheme(*theme);

    // 读取并解析 DSC。
    auto script=std::make_shared<dsct::DscScript>();
    std::string loadError;
    {
        std::ifstream in(o.dsc,std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        if(o.dsc.empty() || bytes.empty()) loadError=diva::Trf(diva::Tx::preview_load_failed,{{"path",Utf8(o.dsc.wstring())}});
        else dsct::ParseDsc(bytes.data(),bytes.size(),*script);
    }
    auto timeline=dsct::BuildTimeline(script);
    // --json：只导出时间线 JSON 后退出，不建窗口。
    if(!o.json.empty()) {
        if(!loadError.empty()) return 4;
        std::error_code ec;fs::create_directories(o.json.parent_path(),ec);
        std::ofstream(o.json,std::ios::binary)<<dsct::ExportTimelineJson(*timeline);
        return script->error.empty()?0:5;
    }

    WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=PreviewWindow;wc.hInstance=instance;wc.lpszClassName=L"DivaDSCTimelinePreview";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    RegisterClassExW(&wc);
    const std::wstring title=Wide(diva::Tr(diva::Tx::preview_title));
    RECT rect{0,0,o.width,o.height};AdjustWindowRect(&rect,o.smoke?WS_POPUP:WS_OVERLAPPEDWINDOW,FALSE);
    HWND window=CreateWindowExW(0,wc.lpszClassName,title.c_str(),o.smoke?WS_POPUP:WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
        rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);

    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;ComPtr<IDXGISwapChain> chain;
    HRESULT hr=E_FAIL;
    if(!o.smoke) {
        DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=2;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&chain,&device,nullptr,&context);
        if(FAILED(hr)) hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&chain,&device,nullptr,&context);
    }
    const bool offscreen=FAILED(hr);
    if(offscreen) {
        device.Reset();context.Reset();
        hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
        if(SUCCEEDED(hr)) chain.Attach(new OffscreenSwapChain(device.Get(),window,static_cast<UINT>(o.width),static_cast<UINT>(o.height)));
    }
    if(FAILED(hr)) return 2;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    const float scale=dsct::ResolveTimelineUiScale(0.0f,static_cast<float>(o.width),static_cast<float>(o.height));
    diva::SetUiScale(scale);
    diva::ApplyUiTheme(ImGui::GetStyle());
    const auto fonts=dsct::SetupTimelineFonts(scale);
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(device.Get(),context.Get());
    if(!offscreen) ShowWindow(window,SW_SHOWDEFAULT);

    dsct::TimelineView view;
    view.SetTimeline(timeline);
    view.settings.height=o.mode;view.settings.side=o.side;view.settings.playhead=o.playhead;view.settings.zoom=o.zoom;view.settings.showGameplay=o.gameplay;
    if(o.expandChara || o.mode==dsct::HeightMode::Expanded) view.SetCharaExpanded(true);
    if(o.mode==dsct::HeightMode::Expanded) view.SetOtherExpanded(true);
    // 离线预览模拟 PVSeek 锚点（起点 + 动作 + 切场），便于点击标尺测试与截图核对。
    std::vector<dsct::SeekAnchor> demoAnchors;
    demoAnchors.push_back({0.0,0});
    for(const auto& c:timeline->clips) {
        if(c.opcode==dsct::op::SetMotion) demoAnchors.push_back({c.startMs,1});
        else if(c.opcode==dsct::op::ChangeField) demoAnchors.push_back({c.startMs,2});
    }
    std::sort(demoAnchors.begin(),demoAnchors.end(),[](const dsct::SeekAnchor& a,const dsct::SeekAnchor& b){return a.timeMs<b.timeMs;});
    const auto offlineLyrics=LoadOfflineLyrics(o.dsc);
    const std::string fileName=Utf8(o.dsc.filename().wstring());
    double playhead=o.timeMs;
    bool paused=o.paused;
    // 自动截图：先以固定 60fps 步长模拟播放 --play 毫秒（检查翻页），再按 --paused 决定截图状态。
    const int simulateFrames=o.smoke?static_cast<int>(std::ceil(o.playMs/1000.0*60.0)):0;
    int frame=0;bool saved=false;double cpuMs=0;int cpuFrames=0;
    auto last=std::chrono::steady_clock::now();
    MSG msg{};
    while(msg.message!=WM_QUIT) {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(msg.message==WM_QUIT) break;
        const auto now=std::chrono::steady_clock::now();
        const double dt=o.smoke?1000.0/60.0:std::chrono::duration<double,std::milli>(now-last).count();
        last=now;
        const bool simulating=o.smoke && frame<simulateFrames;
        const bool effectivePaused=o.smoke?(!simulating && paused):paused;
        if(!effectivePaused && (simulating || !o.smoke)) playhead=std::min(playhead+dt,timeline->durationMs);
        if(o.smoke && frame==simulateFrames) {
            const int sel=FindSelection(*timeline,o);
            if(sel>=0) view.Select(sel);
        }

        RECT client{};GetClientRect(window,&client);
        if(!offscreen && client.right>0 && client.bottom>0) {
            DXGI_SWAP_CHAIN_DESC cd{};chain->GetDesc(&cd);
            if(cd.BufferDesc.Width!=UINT(client.right) || cd.BufferDesc.Height!=UINT(client.bottom)) {context->OMSetRenderTargets(0,nullptr,nullptr);chain->ResizeBuffers(0,client.right,client.bottom,DXGI_FORMAT_UNKNOWN,0);}
        }
        const auto frameStart=std::chrono::steady_clock::now();
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if(offscreen) ImGui::GetIO().DisplaySize={float(o.width),float(o.height)};
        ImGui::NewFrame();
        // 预览专用快捷键（游戏内热键在 Phase 2 另行配置）。
        if(!o.smoke) {
            if(ImGui::IsKeyPressed(ImGuiKey_Space)) paused=!paused;
            if(ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {playhead=std::max(0.0,playhead-5000);view.OnSeek();}
            if(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {playhead=std::min(timeline->durationMs,playhead+5000);view.OnSeek();}
            if(ImGui::IsKeyPressed(ImGuiKey_H)) view.CycleHeight();
            if(ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)) view.ZoomIn();
            if(ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)) view.ZoomOut();
            if(ImGui::IsKeyPressed(ImGuiKey_M)) view.TogglePlayheadMode();
            if(ImGui::IsKeyPressed(ImGuiKey_T)) view.ToggleSide();
            if(ImGui::IsKeyPressed(ImGuiKey_G)) view.ToggleGameplay();
        }
        // 模拟游戏画面区域：深色底、16:9 参考框与说明文字。
        {
            ImDrawList* bg=ImGui::GetBackgroundDrawList();
            const ImVec2 size=ImGui::GetIO().DisplaySize;
            bg->AddRectFilledMultiColor({0,0},size,IM_COL32(28,44,60,255),IM_COL32(40,60,84,255),IM_COL32(22,30,40,255),IM_COL32(18,24,32,255));
            for(float x=0;x<size.x;x+=std::round(96*scale)) bg->AddLine({x,0},{x,size.y},IM_COL32(255,255,255,12));
            for(float y=0;y<size.y;y+=std::round(96*scale)) bg->AddLine({0,y},{size.x,y},IM_COL32(255,255,255,12));
            const char* label=diva::Tr(diva::Tx::preview_game_area);
            const ImVec2 ts=ImGui::CalcTextSize(label);
            bg->AddText({(size.x-ts.x)*0.5f,size.y*0.30f},IM_COL32(255,255,255,140),label);
            const std::string summary=loadError.empty()?diva::Trf(diva::Tx::preview_summary,{{"events",std::to_string(script->events.size())},
                {"fields",std::to_string(timeline->fieldChanges)},{"duration",FormatDuration(timeline->durationMs)}}):loadError;
            const ImVec2 ss=ImGui::CalcTextSize(summary.c_str());
            bg->AddText({(size.x-ss.x)*0.5f,size.y*0.30f+ts.y*1.6f},IM_COL32(255,255,255,110),summary.c_str());
            if(loadError.empty() && !script->error.empty()) {
                const char* warn=diva::Tr(diva::Tx::preview_parse_incomplete);
                const ImVec2 ws=ImGui::CalcTextSize(warn);
                bg->AddText({(size.x-ws.x)*0.5f,size.y*0.30f+ts.y*3.2f},IM_COL32(255,160,160,220),warn);
            }
            if(!o.smoke) bg->AddText(fonts.label,fonts.label->FontSize,{std::round(16*scale),std::round(12*scale)},IM_COL32(255,255,255,150),diva::Tr(diva::Tx::preview_keys));
        }
        dsct::TimelineFrameInput input;
        input.playheadMs=playhead;input.paused=effectivePaused;input.uiScale=scale;input.labelFont=fonts.label;input.title=fileName.c_str();
        input.hotkeys={"H","+","-","T","M","G"};
        input.seek.available=true;input.seek.freeSeek=true;input.seek.anchors=&demoAnchors;
        input.lyrics=offlineLyrics.empty()?nullptr:&offlineLyrics;
        if(o.smoke) input.seek.selectedMs=std::min(timeline->durationMs,playhead+2000.0);
        input.forcePullTab=o.pullTab;
        input.forceHoverTooltip=o.hoverTooltip;
        const auto result=view.Draw(input);
        if(result.hasSeekRequest) {playhead=std::clamp(result.seekTargetMs,0.0,timeline->durationMs);view.OnSeek();}
        ImGui::Render();
        ComPtr<ID3D11Texture2D> back;ComPtr<ID3D11RenderTargetView> target;
        if(SUCCEEDED(chain->GetBuffer(0,IID_PPV_ARGS(&back))) && SUCCEEDED(device->CreateRenderTargetView(back.Get(),nullptr,&target))) {
            const float clear[]={0.05f,0.07f,0.10f,1};
            context->ClearRenderTargetView(target.Get(),clear);
            ID3D11RenderTargetView* rtv=target.Get();
            context->OMSetRenderTargets(1,&rtv,nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        }
        if(frame>simulateFrames+3) {cpuMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-frameStart).count();++cpuFrames;}
        if(o.smoke && frame==simulateFrames+20) {
            std::error_code ec;fs::create_directories(o.output.parent_path(),ec);
            saved=Screenshot(chain.Get(),device.Get(),context.Get(),o.output);
            // 开发者诊断日志（中文），与截图同名 .log。
            auto logPath=o.output;logPath.replace_extension(".log");
            std::ofstream log(logPath,std::ios::binary);
            const auto& v=view.View();
            log<<"DSC 文件："<<Utf8(o.dsc.wstring())<<"\n";
            log<<"读取错误："<<(loadError.empty()?"无":loadError)<<"\n";
            log<<"签名：0x"<<std::hex<<script->signature<<std::dec<<"，新参数布局："<<script->newLayout<<"\n";
            log<<"解析：事件 "<<script->events.size()<<"，消耗字节 "<<script->consumedBytes<<" / "<<script->totalBytes<<"，END："<<script->endFound
               <<"，错误："<<(script->error.empty()?"无":script->error)<<"\n";
            log<<"时间线：片段 "<<timeline->clips.size()<<"，紧凑轨 "<<timeline->compactLanes.size()<<"，展开轨 "<<timeline->expandedLanes.size()
               <<"，场景切换 "<<timeline->fieldChanges<<"，节拍分段 "<<timeline->beats.size()<<"，语义未确认事件 "<<timeline->unconfirmedEvents
               <<"，时长 "<<timeline->durationMs<<" ms\n";
            log<<"播放头："<<playhead<<" ms，暂停："<<effectivePaused<<"，视窗："<<v.startMs<<" ~ "<<v.EndMs()<<" ms（长 "<<v.lengthMs<<"），翻页次数："<<view.PageFlips()
               <<"，选中片段："<<view.Selected()<<"\n";
            log<<"占用高度："<<result.occupiedHeight<<" / "<<o.height<<" 像素（"<<(result.occupiedHeight*100.0/o.height)<<"%）\n";
            log<<"截图："<<(saved?"成功":"失败")<<"，WARP 离屏："<<offscreen<<"，界面倍率："<<scale<<"\n";
            log<<"CPU 平均帧耗时（不含 Present）："<<(cpuFrames?cpuMs/cpuFrames:0)<<" ms；仅为离线预览测量，不代表游戏内帧耗时。\n";
            const auto* draw=ImGui::GetDrawData();
            log<<"绘制顶点："<<draw->TotalVtxCount<<"，索引："<<draw->TotalIdxCount<<"\n";
            PostMessageW(window,WM_CLOSE,0,0);
        }
        chain->Present(1,0);
        ++frame;
        if(o.smoke && frame>simulateFrames+200) break;
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    DestroyWindow(window);
    CoUninitialize();
    return o.smoke && !saved?3:0;
}
