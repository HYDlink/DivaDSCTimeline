// DivaDSCTimeline：PC 1.03 原生地址与结构偏移（只读）。
// 全部为 RVA（相对 DivaMegaMix.exe 模块基址）。来源：DivaPVSeek/src/native_layout.h 与
// DivaPVSeek/docs/PHASE1_STATIC_RE.md（静态反汇编结论，尚未实机验证）。本插件只读这些地址，从不写入。
#pragma once
#include <cstddef>
#include <cstdint>

namespace dsct::native {

// ---- 构建身份：不符则不读任何原生地址 ----
inline constexpr uint32_t kExpectedTimeDateStamp=1666920875;
inline constexpr uint32_t kExpectedSizeOfImage=602353664;

// ---- 全局 ----
inline constexpr uintptr_t kPvGameInstance=0x12C2330;   // pv_game 静态实例
inline constexpr uintptr_t kGameType=0xDAE930;          // int32 游戏类型（PV 鉴赏推定为 2）
inline constexpr uintptr_t kDscOpcodeTable=0xDAC350;    // 原生 DSC 定义表：24 字节/项
inline constexpr size_t kDscOpcodeRecordSize=24;
inline constexpr size_t kDscOpcodeCount=107;

// ---- pv_game 偏移 ----
inline constexpr size_t kPvGameLoaded=0x0;              // uint8：已加载
inline constexpr size_t kPvGamePvData=0xC8;             // pv_game_pv_data 内嵌对象
inline constexpr size_t kPvGamePauseRequest=0x2DBE9;    // uint8：原生暂停请求
inline constexpr size_t kPvGamePaused=0x2DBEA;          // uint8：非 0 时 PV 不推进
inline constexpr size_t kPvGameCurrentTime=0x2D348;     // int64：本帧 PV 时间（纳秒）
inline constexpr size_t kPvGamePvDbPtr=0x2D2B8;         // pv_db_pv*（0x244D65 set_lyric 反汇编核对）

// ---- pv_db_pv 歌词容器偏移（0x244D6C / 0x4BBA30 反汇编核对）----
inline constexpr size_t kPvDbLyricVector=0x70;          // std::vector<LyricEntry>：+0 begin, +8 end
inline constexpr size_t kPvDbLyricEntrySize=0x28;       // 每项 0x28 字节：+0 int32 index，+8 MSVC std::string（UTF-8）

// ---- pv_game_pv_data 偏移 ----
inline constexpr size_t kPvDataInitialized=0x0;         // uint8
inline constexpr size_t kPvDataDscBuffer=0xC;           // int32[45000]
inline constexpr size_t kPvDataDscCapacity=45000;
inline constexpr size_t kPvDataCurrTime=0x2BF40;        // int64 纳秒
inline constexpr size_t kPvDataFormatFlag=0x2C4E1;      // uint8：0 旧格式 / 1 FT

// [自拟，DivaInGameSearch/DivaPVSeek 已核对] const char*()，返回形如 "lang2/cn" 的游戏语言目录；调用前核对 0x239835 处的 call。
inline constexpr uintptr_t kGetLanguageDirectory=0x2C8D30;
inline constexpr uintptr_t kGetLanguageDirectoryCall=0x239835;
inline constexpr uint8_t kGetLanguageDirectoryCallBytes[]={0xE8,0xF6,0xF4,0x08,0x00};

// MODE_SELECT 在 FT 格式且游戏类型 >= 5 时少消费一个参数（0x24DC60）。
inline constexpr int kModeSelectShortTypeMin=5;

}
