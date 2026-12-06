#pragma once
// DivaPVSeek 动态联动桥接（无强依赖：通过 GetModuleHandleW + GetProcAddress 绑定 C ABI v1）。
#include "game_bridge/seek_api.h"
#include "timeline_ui/timeline_view.h"
#include <cstdint>
#include <string>
#include <vector>

namespace dsct {

class SeekBridge {
public:
    // 在 PostInit 中调用；若 DivaPVSeek.dll 已加载且 ABI 版本匹配则返回 true。
    bool Attach(std::string& diag);
    bool Attached() const { return attached; }
    // 每帧拉取一次状态与锚点缓存（仅在 dscHash 或锚点数变化时重新拉取锚点）。
    SeekOverlayInput Poll();
    // 请求跳转到 targetMs（毫秒）；exact 为 true 时请求精确跳转（需 PVSeek 开启 free_seek）。
    int32_t RequestSeek(double targetMs,bool exact) const;
    // 控制是否抑制 DivaPVSeek 自带小时间轴与提示条；仅在状态变化时下发。
    void SetOverlaySuppressed(bool suppressed);

private:
    bool attached=false;
    bool suppressedState=false;
    uint64_t cachedHash=0;
    int32_t cachedAnchorCount=-1;
    std::vector<SeekAnchor> anchors;
    PvSeek_GetApiVersion_t fnVersion=nullptr;
    PvSeek_GetState_t fnGetState=nullptr;
    PvSeek_GetAnchors_t fnGetAnchors=nullptr;
    PvSeek_RequestSeek_t fnRequestSeek=nullptr;
    PvSeek_SetOverlaySuppressed_t fnSetSuppressed=nullptr;
};

}
