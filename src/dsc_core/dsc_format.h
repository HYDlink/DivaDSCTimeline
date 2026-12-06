#pragma once
// FT 格式 DSC 解析。指令名、参数个数与参数语义均来自 ReDIVA（MIT），见 ft_opcodes.inc。
// 本模块不依赖游戏与 ImGui，可在 DLL、离线预览和单元测试中共用。
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace dsct {

inline constexpr int kFtOpcodeCount=107;
// 文件头签名不小于该值时使用新参数长度列（ReDIVA dsc::get_dsc_get_func_length 的 has_perf_id）。
inline constexpr uint32_t kNewLayoutSignature=0x10101514;

// ReDIVA 执行器对该 opcode 的处理情况；决定详情面板能否给出参数语义。
enum class SemanticStatus { Implemented, EmptyBranch, NotHandled };

// 单个参数的语义：序号、ReDIVA 中的变量名、显示缩放（原始整数 × scale）。
struct ParamInfo { int index; const char* name; float scale; };

struct OpcodeInfo {
    int id;
    int lengthOld;       // 旧版参数个数
    int length;          // 新版参数个数
    const char* name;
    SemanticStatus status;
    bool robFirst;       // 第 0 个参数是否为角色序号（rob_id）
    const ParamInfo* params;
    int paramCount;
};

// 常用 opcode 编号（与 ReDIVA FT 表一致）。
namespace op {
enum : int {
    End=0, Time=1, MikuMove=2, MikuRot=3, MikuDisp=4, MikuShadow=5, Target=6, SetMotion=7, SetPlaydata=8,
    Effect=9, FadeinField=10, EffectOff=11, SetCamera=12, DataCamera=13, ChangeField=14, HideField=15,
    MoveField=16, FadeoutField=17, EyeAnim=18, MouthAnim=19, HandAnim=20, LookAnim=21, Expression=22,
    LookCamera=23, Lyric=24, MusicPlay=25, ModeSelect=26, EditMotion=27, BarTimeSet=28, MoveCamera=31,
    PvEnd=32, SceneFade=52, PvBranchMode=65, DataCameraStart=66, EditCamera=81,
};
}

// 参数 id 为 opcode 编号；超出范围返回 nullptr。
const OpcodeInfo* FtOpcode(int id);
// 参数 id/newLayout 为 opcode 编号与是否新参数布局；返回参数个数，未知 opcode 返回 -1。
int FtParamCount(int id,bool newLayout);

// 一条已解析的指令。time 为该指令生效时刻（最近一条 TIME 的值，单位 10 微秒）。
struct DscEvent {
    int index=0;            // 在事件数组中的序号
    int opcode=0;
    uint32_t byteOffset=0;  // opcode 字在文件中的字节偏移
    int64_t time=0;
    int branch=0;           // PV_BRANCH_MODE：0 全局，1 失败分支，2 成功分支
    uint32_t paramOffset=0; // 在 DscScript::params 中的起点
    uint16_t paramCount=0;
};

struct DscScript {
    uint32_t signature=0;
    bool hasSignature=false;
    bool newLayout=true;
    bool endFound=false;          // 是否以 END 正常结束
    size_t totalBytes=0;
    size_t consumedBytes=0;       // 含签名与 END 字
    std::vector<DscEvent> events; // 不含 END
    std::vector<int32_t> params;
    std::string error;            // 开发者诊断（中文），空表示无错误

    std::span<const int32_t> Params(const DscEvent& e) const {
        return {params.data()+e.paramOffset,e.paramCount};
    }
    // 参数 e/k 为事件与参数序号；越界返回 fallback。
    int32_t Param(const DscEvent& e,int k,int32_t fallback=0) const {
        return k>=0 && k<e.paramCount?params[e.paramOffset+k]:fallback;
    }
};

// 参数布局选择：Auto 按文件头签名判断（ReDIVA dsc::parse）；游戏内存缓冲按原生格式标志强制指定。
enum class DscLayout { Auto, Old, New };
struct ParseOptions {
    DscLayout layout=DscLayout::Auto;
    // PC 1.03 原生规则（0x24DC60）：FT 格式且游戏类型 >= 5 时 MODE_SELECT 少一个参数。只用于解析游戏内存缓冲。
    bool modeSelectShort=false;
};

// 参数 data/size 为 DSC 文件内容；按 ReDIVA dsc::parse 的 FT 规则切分。返回是否完整解析到 END。
// 遇到未知 opcode 或数据截断时停止，已解析部分保留在 out 中，原因写入 out.error。
bool ParseDsc(const void* data,size_t size,DscScript& out,const ParseOptions& options={});

// 参数 time 为 10 微秒单位；返回毫秒。
inline double TimeToMs(int64_t time) { return static_cast<double>(time)/100.0; }

}
