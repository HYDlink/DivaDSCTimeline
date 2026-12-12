#include "pv_bridge.h"
#include "native_layout.h"
#include "dsc_core/dsc_format.h"
#include <Windows.h>
#include <cstring>

namespace dsct {
namespace nl=native;

bool SafeCopy(void* dst,const void* src,size_t n) {
    __try {
        std::memcpy(dst,src,n);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint64_t HashWords(const int32_t* words,size_t count) {
    uint64_t h=1469598103934665603ull;
    for(size_t i=0;i<count;++i) {h^=static_cast<uint32_t>(words[i]);h*=1099511628211ull;}
    return h;
}

bool PvBridge::Initialize(uintptr_t moduleBase,std::string& diagnostic) {
    base=moduleBase;ready=false;
    IMAGE_DOS_HEADER dos{};
    if(!base || !SafeCopy(&dos,reinterpret_cast<void*>(base),sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE) {
        diagnostic="无法读取宿主 PE 头，插件停用";return false;
    }
    IMAGE_NT_HEADERS64 nt{};
    if(!SafeCopy(&nt,reinterpret_cast<void*>(base+dos.e_lfanew),sizeof(nt)) || nt.Signature!=IMAGE_NT_SIGNATURE) {
        diagnostic="宿主 NT 头异常，插件停用";return false;
    }
    const uint32_t stamp=nt.FileHeader.TimeDateStamp,size=nt.OptionalHeader.SizeOfImage;
    if(stamp!=nl::kExpectedTimeDateStamp || size!=nl::kExpectedSizeOfImage) {
        diagnostic="宿主构建 TimeDateStamp="+std::to_string(stamp)+" SizeOfImage="+std::to_string(size)+"，与 PC 1.03 不匹配，插件停用";
        return false;
    }
    diagnostic="宿主构建 TimeDateStamp="+std::to_string(stamp)+" SizeOfImage="+std::to_string(size)+"，匹配 PC 1.03";
    ready=true;
    return true;
}

PvState PvBridge::Read() const {
    PvState s;
    if(!ready) return s;
    const auto* g=reinterpret_cast<const uint8_t*>(base+nl::kPvGameInstance);
    uint8_t loaded=0,initialized=0,pauseReq=0,paused=0,format=1;
    int64_t t=0,dt=0;int32_t type=-1;
    s.readable=SafeCopy(&loaded,g+nl::kPvGameLoaded,1)
        && SafeCopy(&initialized,g+nl::kPvGamePvData+nl::kPvDataInitialized,1)
        && SafeCopy(&pauseReq,g+nl::kPvGamePauseRequest,1)
        && SafeCopy(&paused,g+nl::kPvGamePaused,1)
        && SafeCopy(&t,g+nl::kPvGameCurrentTime,8)
        && SafeCopy(&dt,g+nl::kPvGamePvData+nl::kPvDataCurrTime,8)
        && SafeCopy(&format,g+nl::kPvGamePvData+nl::kPvDataFormatFlag,1)
        && SafeCopy(&type,reinterpret_cast<const void*>(base+nl::kGameType),4);
    if(!s.readable) return s;
    s.loaded=loaded!=0 && initialized!=0;
    s.paused=pauseReq!=0 || paused!=0;
    s.timeNs=t;s.dataTimeNs=dt;s.gameType=type;s.ftFormat=format!=0;
    return s;
}

bool PvBridge::SnapshotDsc(std::vector<int32_t>& out) const {
    if(!ready) return false;
    out.resize(nl::kPvDataDscCapacity);
    const auto* src=reinterpret_cast<const uint8_t*>(base+nl::kPvGameInstance)+nl::kPvGamePvData+nl::kPvDataDscBuffer;
    return SafeCopy(out.data(),src,out.size()*sizeof(int32_t));
}

bool PvBridge::ReadLyrics(std::unordered_map<int,std::string>& out) const {
    out.clear();
    if(!ready) return false;
    const auto* g=reinterpret_cast<const uint8_t*>(base+nl::kPvGameInstance);
    uintptr_t pvPtr=0;
    if(!SafeCopy(&pvPtr,g+nl::kPvGamePvDbPtr,sizeof(pvPtr)) || pvPtr<0x10000) return false;
    struct VecRange { uintptr_t begin=0,end=0; } vec{};
    if(!SafeCopy(&vec,reinterpret_cast<const void*>(pvPtr+nl::kPvDbLyricVector),sizeof(vec))) return false;
    if(vec.begin<0x10000 || vec.end<vec.begin) return false;
    const size_t bytes=vec.end-vec.begin;
    if(bytes%nl::kPvDbLyricEntrySize!=0) return false;
    const size_t count=bytes/nl::kPvDbLyricEntrySize;
    if(count==0 || count>4096) return count==0;
    struct RawEntry {
        int32_t index;
        int32_t pad;
        union { char buf[16]; uintptr_t ptr; } storage;
        uint64_t size;
        uint64_t capacity;
    };
    static_assert(sizeof(RawEntry)==nl::kPvDbLyricEntrySize);
    std::vector<RawEntry> entries(count);
    if(!SafeCopy(entries.data(),reinterpret_cast<const void*>(vec.begin),bytes)) return false;
    for(const auto& e:entries) {
        if(e.size==0 || e.size>512 || e.capacity<e.size) continue;
        std::string text;
        if(e.capacity<16) {
            text.assign(e.storage.buf,static_cast<size_t>(e.size));
        } else {
            if(e.storage.ptr<0x10000) continue;
            text.resize(static_cast<size_t>(e.size));
            if(!SafeCopy(text.data(),reinterpret_cast<const void*>(e.storage.ptr),text.size())) continue;
        }
        // 去掉末尾空字符并把换行统一成空格，避免单行轨道上断行错位。
        while(!text.empty() && text.back()=='\0') text.pop_back();
        for(char& ch:text) if(ch=='\r' || ch=='\n') ch=' ';
        if(!text.empty()) out[e.index]=std::move(text);
    }
    return true;
}

namespace {
bool ReadLanguageDirectoryRaw(uintptr_t base,char* out,size_t cap) {
    __try {
        if(std::memcmp(reinterpret_cast<const void*>(base+nl::kGetLanguageDirectoryCall),nl::kGetLanguageDirectoryCallBytes,
            sizeof(nl::kGetLanguageDirectoryCallBytes))!=0) return false;
        const char* dir=reinterpret_cast<const char*(__fastcall*)()>(base+nl::kGetLanguageDirectory)();
        if(!dir) return false;
        for(size_t i=0;i+1<cap;++i) {
            out[i]=dir[i];
            if(!dir[i]) return true;
        }
        return false;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}

std::string PvBridge::ReadGameLanguage() const {
    if(!ready) return {};
    char out[32]{};
    if(!ReadLanguageDirectoryRaw(base,out,sizeof(out))) return {};
    const std::string path(out);
    const size_t slash=path.find_last_of('/');
    const std::string code=slash==std::string::npos?path:path.substr(slash+1);
    for(const char* valid:{"jp","en","cn","tw","kr","fr","ge","it","sp"}) if(code==valid) return code;
    return {};
}

std::vector<std::string> PvBridge::CompareOpcodeTable() const {
    std::vector<std::string> diffs;
    if(!ready) {diffs.push_back("宿主未就绪，未核对");return diffs;}
    for(size_t i=0;i<nl::kDscOpcodeCount;++i) {
        struct Rec {int32_t id,oldCount,ftCount,unk;uint64_t name;} rec{};
        if(!SafeCopy(&rec,reinterpret_cast<const void*>(base+nl::kDscOpcodeTable+i*nl::kDscOpcodeRecordSize),sizeof(rec))) {
            diffs.push_back("原生定义表第 "+std::to_string(i)+" 项读取失败");break;
        }
        char name[48]{};
        if(rec.name<base || rec.name>=base+nl::kExpectedSizeOfImage || !SafeCopy(name,reinterpret_cast<const void*>(rec.name),sizeof(name)-1)) name[0]=0;
        const auto* info=FtOpcode(static_cast<int>(i));
        if(!info) {diffs.push_back("ReDIVA 表缺第 "+std::to_string(i)+" 项");continue;}
        if(rec.id!=static_cast<int32_t>(i) || rec.oldCount!=info->lengthOld || rec.ftCount!=info->length || std::strcmp(name,info->name)!=0) {
            diffs.push_back("第 "+std::to_string(i)+" 项：原生 "+std::to_string(rec.id)+"/"+std::to_string(rec.oldCount)+"/"+std::to_string(rec.ftCount)+"/"+name
                +"，ReDIVA "+std::to_string(info->id)+"/"+std::to_string(info->lengthOld)+"/"+std::to_string(info->length)+"/"+info->name);
        }
    }
    return diffs;
}

}
