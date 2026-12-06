#include "game_bridge/seek_bridge.h"
#include <Windows.h>
#include <algorithm>

namespace dsct {

bool SeekBridge::Attach(std::string& diag) {
    attached=false;
    suppressedState=false;
    HMODULE mod=GetModuleHandleW(L"DivaPVSeek.dll");
    if(!mod) {
        diag="未检测到 DivaPVSeek.dll，跳过进度跳转联动";
        return false;
    }
    fnVersion=reinterpret_cast<PvSeek_GetApiVersion_t>(GetProcAddress(mod,"PvSeek_GetApiVersion"));
    fnGetState=reinterpret_cast<PvSeek_GetState_t>(GetProcAddress(mod,"PvSeek_GetState"));
    fnGetAnchors=reinterpret_cast<PvSeek_GetAnchors_t>(GetProcAddress(mod,"PvSeek_GetAnchors"));
    fnRequestSeek=reinterpret_cast<PvSeek_RequestSeek_t>(GetProcAddress(mod,"PvSeek_RequestSeek"));
    fnSetSuppressed=reinterpret_cast<PvSeek_SetOverlaySuppressed_t>(GetProcAddress(mod,"PvSeek_SetOverlaySuppressed"));
    if(!fnVersion || !fnGetState || !fnGetAnchors || !fnRequestSeek || !fnSetSuppressed) {
        diag="检测到 DivaPVSeek.dll，但导出接口不完整，跳过联动";
        return false;
    }
    const uint32_t ver=fnVersion();
    if(ver!=PVSEEK_API_VERSION) {
        diag="检测到 DivaPVSeek.dll，但 API 版本不匹配（期望 "+std::to_string(PVSEEK_API_VERSION)+"，实际 "+std::to_string(ver)+"），跳过联动";
        return false;
    }
    attached=true;
    diag="已联动 DivaPVSeek.dll（API v"+std::to_string(ver)+"）";
    return true;
}

SeekOverlayInput SeekBridge::Poll() {
    SeekOverlayInput out;
    if(!attached || !fnGetState) return out;
    PvSeekState st{};
    st.size=sizeof(PvSeekState);
    if(!fnGetState(&st) || !st.available) {
        cachedHash=0;
        cachedAnchorCount=-1;
        anchors.clear();
        return out;
    }
    if(st.dscHash!=cachedHash || st.anchorCount!=cachedAnchorCount) {
        anchors.clear();
        if(st.anchorCount>0) {
            const int32_t cap=std::min<int32_t>(st.anchorCount,4096);
            std::vector<int64_t> times(static_cast<size_t>(cap));
            std::vector<int32_t> kinds(static_cast<size_t>(cap));
            const int32_t total=fnGetAnchors(times.data(),kinds.data(),cap);
            const int32_t count=std::min(cap,std::max<int32_t>(0,total));
            anchors.reserve(static_cast<size_t>(count));
            for(int32_t i=0;i<count;++i) {
                anchors.push_back({static_cast<double>(times[static_cast<size_t>(i)])/1e6,kinds[static_cast<size_t>(i)]});
            }
        }
        cachedHash=st.dscHash;
        cachedAnchorCount=st.anchorCount;
    }
    out.available=true;
    out.busy=st.busy!=0;
    out.freeSeek=st.freeSeek!=0;
    out.selectedMs=st.selectedNs>=0?static_cast<double>(st.selectedNs)/1e6:-1.0;
    out.anchors=&anchors;
    return out;
}

int32_t SeekBridge::RequestSeek(double targetMs,bool exact) const {
    if(!attached || !fnRequestSeek) return PVSEEK_ERR_UNAVAILABLE;
    if(targetMs<0.0) targetMs=0.0;
    const int64_t ns=static_cast<int64_t>(targetMs*1e6);
    const uint32_t flags=exact?PVSEEK_REQUEST_EXACT:PVSEEK_REQUEST_SNAP;
    return fnRequestSeek(ns,flags);
}

void SeekBridge::SetOverlaySuppressed(bool suppressed) {
    if(!attached || !fnSetSuppressed || suppressed==suppressedState) return;
    fnSetSuppressed(suppressed?1:0);
    suppressedState=suppressed;
}

}
