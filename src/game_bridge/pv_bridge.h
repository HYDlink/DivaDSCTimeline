#pragma once
// 只读游戏状态：构建身份核对、PV 播放头 / 暂停 / DSC 缓冲快照。全部读取经 SEH 保护，失败返回 false，不写游戏内存。
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace dsct {

struct PvState {
    bool readable=false;      // 本帧读取成功
    bool loaded=false;        // pv_game 已加载且 DSC 执行器已初始化
    bool paused=false;        // 原生暂停（请求或生效）
    int64_t timeNs=0;         // pv_game 本帧 PV 时间
    int64_t dataTimeNs=0;     // pv_data curr_time（对照用）
    int gameType=-1;
    bool ftFormat=true;
};

class PvBridge {
public:
    // 参数 base 为 DivaMegaMix.exe 模块基址；核对构建身份，返回是否可以读取。diagnostic 写入中文说明。
    bool Initialize(uintptr_t base,std::string& diagnostic);
    bool Ready() const { return ready; }
    // 读取本帧状态（约十几个字节）。
    PvState Read() const;
    // 参数 out 为输出缓冲；复制整块 DSC 缓冲（45000 字），返回是否成功。
    bool SnapshotDsc(std::vector<int32_t>& out) const;
    // 读取当前已加载 PV 的内存歌词表（lyric_index -> UTF-8 文本）；仅换曲时调用一次，全程 SEH 保护。
    bool ReadLyrics(std::unordered_map<int,std::string>& out) const;
    // 读取游戏当前界面语言代码（cn/tw/jp/en 等，先核对调用点字节并经 SEH 保护）；失败返回空。
    std::string ReadGameLanguage() const;
    // 将原生 DSC 定义表与 ReDIVA 生成的 ft_opcodes.inc 逐项对照；返回不一致条目的中文描述（空表示一致）。
    std::vector<std::string> CompareOpcodeTable() const;

private:
    uintptr_t base=0;
    bool ready=false;
};

// 参数 dst/src/n 为复制目标、源地址与字节数；访问异常时返回 false。
bool SafeCopy(void* dst,const void* src,size_t n);
// FNV-1a 64 位哈希，用于判断 DSC 缓冲是否换曲。
uint64_t HashWords(const int32_t* words,size_t count);

}
