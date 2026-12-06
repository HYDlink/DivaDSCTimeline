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
