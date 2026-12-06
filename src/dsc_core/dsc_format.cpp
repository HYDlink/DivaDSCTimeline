#include "dsc_format.h"
#include <cstring>

namespace dsct {
namespace {
#include "ft_opcodes.inc"
}

const OpcodeInfo* FtOpcode(int id) {
    return id>=0 && id<kFtOpcodeCount?&kFtOpcodes[id]:nullptr;
}

int FtParamCount(int id,bool newLayout) {
    const auto* info=FtOpcode(id);
    if(!info) return -1;
    return newLayout?info->length:info->lengthOld;
}

bool ParseDsc(const void* data,size_t size,DscScript& out,const ParseOptions& options) {
    out=DscScript{};
    out.totalBytes=size;
    const size_t words=size/4;
    if(!data || words==0) {out.error="文件为空或不足 4 字节";return false;}
    auto read=[&](size_t i) {int32_t v;std::memcpy(&v,static_cast<const char*>(data)+i*4,4);return v;};
    size_t i=0;
    // FT：首字不小于 0x10000000 视为签名（ReDIVA dsc::parse 默认分支）。
    if(static_cast<uint32_t>(read(0))>=0x10000000u) {
        out.signature=static_cast<uint32_t>(read(0));out.hasSignature=true;i=1;
    }
    // 无签名或签名较旧时按 ReDIVA 规则使用旧参数长度。
    out.newLayout=options.layout==DscLayout::Auto?(out.hasSignature && out.signature>=kNewLayoutSignature):options.layout==DscLayout::New;
    out.events.reserve(words/3);
    out.params.reserve(words);
    int64_t time=0;int branch=0;
    while(i<words) {
        const int32_t opcode=read(i);
        if(opcode==op::End) {out.endFound=true;++i;break;}
        int count=FtParamCount(opcode,out.newLayout);
        if(count>0 && opcode==op::ModeSelect && out.newLayout && options.modeSelectShort) --count;
        if(count<0) {out.error="未知 opcode "+std::to_string(opcode)+"，字节偏移 "+std::to_string(i*4);break;}
        if(i+1+static_cast<size_t>(count)>words) {out.error="指令参数被截断，字节偏移 "+std::to_string(i*4);break;}
        DscEvent e;
        e.index=static_cast<int>(out.events.size());
        e.opcode=opcode;
        e.byteOffset=static_cast<uint32_t>(i*4);
        e.paramOffset=static_cast<uint32_t>(out.params.size());
        e.paramCount=static_cast<uint16_t>(count);
        for(int k=0;k<count;++k) out.params.push_back(read(i+1+k));
        if(opcode==op::Time && count>0) time=out.params[e.paramOffset];
        if(opcode==op::PvBranchMode && count>0) {
            const int mode=out.params[e.paramOffset];
            if(mode>=0 && mode<=2) branch=mode;
        }
        e.time=time;e.branch=branch;
        out.events.push_back(e);
        i+=1+count;
    }
    out.consumedBytes=i*4;
    if(out.error.empty() && !out.endFound) out.error="未遇到 END 指令";
    return out.endFound && out.error.empty();
}

}
