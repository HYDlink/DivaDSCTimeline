// dsc_core 自动验收：opcode 表、解析、归约、翻页视窗，以及可选的整目录 .dsc 全量解析。
// 用法：DscCoreTests [.dsc 目录...]；不带参数时只跑合成数据。
#include "dsc_core/dsc_format.h"
#include "dsc_core/dsc_timeline.h"
#include "dsc_core/viewport.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace dsct;
namespace fs=std::filesystem;

static int failures=0;
// 参数 text 为 UTF-8 文本；printf 格式串只用 ASCII，中文文本作为参数传入。
static const char* u8s(const char* text) { return text; }
#define CHECK(cond) do { if(!(cond)) { std::printf("%s %s:%d: %s\n",u8s("失败"),__FILE__,__LINE__,#cond); ++failures; } } while(0)

static std::vector<int32_t> Words(std::initializer_list<int64_t> list) {
    std::vector<int32_t> out;for(auto v:list) out.push_back(static_cast<int32_t>(v));return out;
}

static std::shared_ptr<const Timeline> Build(const std::vector<int32_t>& words,DscScript* copy=nullptr) {
    auto script=std::make_shared<DscScript>();
    ParseDsc(words.data(),words.size()*4,*script);
    if(copy) *copy=*script;
    return BuildTimeline(script);
}

static void TestOpcodeTable() {
    std::set<std::string> names;int empty=0,notHandled=0;
    for(int i=0;i<kFtOpcodeCount;++i) {
        const auto* info=FtOpcode(i);
        CHECK(info && info->id==i);
        names.insert(info->name);
        if(info->status==SemanticStatus::EmptyBranch) ++empty;
        if(info->status==SemanticStatus::NotHandled) ++notHandled;
        for(int k=0;k<info->paramCount;++k) CHECK(info->params[k].index<std::max(info->length,info->lengthOld));
    }
    CHECK(names.size()==static_cast<size_t>(kFtOpcodeCount));
    CHECK(empty==14);
    CHECK(notHandled==1 && FtOpcode(106)->status==SemanticStatus::NotHandled);
    CHECK(FtOpcode(-1)==nullptr && FtOpcode(kFtOpcodeCount)==nullptr);
    CHECK(FtParamCount(op::MikuMove,true)==4 && FtParamCount(op::MikuMove,false)==3);
    CHECK(FtParamCount(op::Target,true)==7);
    CHECK(std::string(FtOpcode(op::ChangeField)->name)=="CHANGE_FIELD");
}

static void TestParse() {
    const auto words=Words({0x15021718,
        op::Time,100000, op::BarTimeSet,120,3, op::ChangeField,1, op::Lyric,1,0xFFFFFFFF,
        op::Time,200000, op::ChangeField,2, op::PvBranchMode,1, op::ChangeField,3, op::PvBranchMode,2, op::ChangeField,4, op::PvBranchMode,0,
        op::Time,300000, op::Lyric,0,0, op::MikuMove,1,1000,2000,3000, op::SetMotion,1,5,-1,1000, op::Expression,1,2,1000,500, op::MouthAnim,1,0,3,100,200,
        op::Time,1000000, op::PvEnd, op::End});
    DscScript s;
    auto tl=Build(words,&s);
    CHECK(s.hasSignature && s.newLayout && s.endFound && s.error.empty());
    CHECK(s.consumedBytes==s.totalBytes);
    CHECK(s.events.size()==19);
    CHECK(s.events[0].byteOffset==4);
    CHECK(TimeToMs(s.events[2].time)==1000.0);
    // 分支归属：CHANGE_FIELD 3 在失败分支，4 在成功分支。
    int fieldSeen=0;
    for(const auto& e:s.events) if(e.opcode==op::ChangeField) {
        const int v=s.Param(e,0);
        if(v==3) CHECK(e.branch==1);
        if(v==4) CHECK(e.branch==2);
        if(v<=2) CHECK(e.branch==0);
        ++fieldSeen;
    }
    CHECK(fieldSeen==4);
    CHECK(tl->fieldChanges==4);
    CHECK(tl->durationMs==10000.0);
    CHECK(tl->beats.size()==1 && tl->beats[0].bpm==120 && tl->beats[0].beatsPerBar==4);
    // 场景区间：分支内指令截断同分支与全局区间，不截断另一分支。
    std::map<int,std::pair<double,double>> field;
    for(const auto& c:tl->clips) if(c.opcode==op::ChangeField) field[c.value]={c.startMs,c.endMs};
    CHECK(field[1].first==1000 && field[1].second==2000);
    CHECK(field[2].second==2000);           // 被同时刻的失败分支 CHANGE_FIELD 3 截断（全局区间也会被分支截断）
    CHECK(field[3].second==10000);          // 失败分支区间不被成功分支截断
    CHECK(field[4].second==10000);
    // 歌词：序号 0 只闭合不开新区间。
    int lyrics=0;
    for(const auto& c:tl->clips) if(c.opcode==op::Lyric) {++lyrics;CHECK(c.value==1 && c.startMs==1000 && c.endMs==3000);}
    CHECK(lyrics==1);
    // 角色指令分别进入 2P 的动作 / 表情 / 嘴型 / 身体子轨。
    bool found2PMotion=false,found2PFace=false,found2PMouth=false,found2PBody=false;
    for(const auto& lane:tl->charaSubLanes) {
        if(lane.chara!=1 || lane.clips.empty()) continue;
        if(lane.kind==LaneKind::CharaMotion) found2PMotion=true;
        if(lane.kind==LaneKind::CharaFace) found2PFace=true;
        if(lane.kind==LaneKind::CharaMouth) found2PMouth=true;
        if(lane.kind==LaneKind::CharaBody) found2PBody=true;
    }
    CHECK(found2PMotion && found2PFace && found2PMouth && found2PBody);
    CHECK(tl->compactLanes.size()==4);
    CHECK(ExportTimelineJson(*tl).find("\"op\":\"CHANGE_FIELD\"")!=std::string::npos);
}

static void TestParseErrors() {
    DscScript s;
    const auto unknown=Words({0x15021718,op::Time,0,999,1,op::End});
    CHECK(!ParseDsc(unknown.data(),unknown.size()*4,s) && !s.error.empty() && s.events.size()==1);
    const auto truncated=Words({0x15021718,op::Time,0,op::MikuMove,1,2});
    CHECK(!ParseDsc(truncated.data(),truncated.size()*4,s) && !s.error.empty());
    const auto noEnd=Words({0x15021718,op::Time,0});
    CHECK(!ParseDsc(noEnd.data(),noEnd.size()*4,s) && !s.endFound);
    CHECK(!ParseDsc(nullptr,0,s));
    // 无签名：旧参数布局（MIKU_MOVE 3 个参数）。
    const auto old=Words({op::Time,0,op::MikuMove,1,2,3,op::End});
    CHECK(ParseDsc(old.data(),old.size()*4,s) && !s.newLayout && s.events.size()==2);
}

// 参数 tl/label 为时间线与说明；以 60fps 扫过全曲，验证每档缩放的翻页不变量。
static void SweepPages(const Timeline& tl,const char* label) {
    for(int zoom=0;zoom<kZoomLevels;++zoom) {
        PageController pages;
        double lastStart=-1e18;int bad=0;
        for(double t=0;t<tl.durationMs;t+=1000.0/60.0) {
            const auto v=pages.Update(tl,t,zoom,PlayheadMode::Page);
            if(!(v.startMs<=t && t<v.EndMs())) ++bad;
            if(v.startMs<lastStart) ++bad;          // 正常播放时页起点只增不减
            lastStart=v.startMs;
        }
        if(bad) std::printf("%s %s zoom=%d bad=%d\n",u8s("失败：视窗不变量违例"),label,zoom,bad);
        CHECK(bad==0);
        const double pageLen=PageLengthMs(tl,0,zoom);
        // 翻页次数应约为 全长 /（页长 × 0.8~0.9），下限放宽，保证确实在翻页。
        if(tl.durationMs>pageLen*3) CHECK(pages.Flips()>=static_cast<int>(tl.durationMs/pageLen));
    }
}

static void TestViewport() {
    // 120 BPM、4/4：一拍 500 ms，一小节 2000 ms。
    const auto words=Words({0x15021718,op::Time,0,op::BarTimeSet,120,3,op::Time,12000000,op::PvEnd,op::End});
    auto tl=Build(words);
    CHECK(PageLengthMs(*tl,0,2)==8000.0);
    CHECK(FloorBar(*tl,4100)==4000.0 && FloorBeat(*tl,4100)==4000.0 && FloorBeat(*tl,4700)==4500.0);
    // 4 小节一页：在 7.2 s（90%）翻页，新页从 6 s 小节线开始。
    PageController pages;
    auto v=pages.Update(*tl,0,2,PlayheadMode::Page);
    CHECK(v.startMs<=0 && v.EndMs()>0);
    v=pages.Update(*tl,100,2,PlayheadMode::Page);
    const double first=v.startMs;
    v=pages.Update(*tl,7100,2,PlayheadMode::Page);CHECK(v.startMs==first);
    v=pages.Update(*tl,7250,2,PlayheadMode::Page);CHECK(pages.Flips()==1);
    CHECK(std::fmod(v.startMs,2000.0)==0.0 && v.startMs>first && v.startMs<=7250-0.1*8000+1e-6);
    // 1 小节一页：小节线无法前进时退回拍线。
    PageController one;
    one.Update(*tl,0,0,PlayheadMode::Page);
    const auto v1=one.Update(*tl,1850,0,PlayheadMode::Page);
    CHECK(one.Flips()==1 && std::fmod(v1.startMs,500.0)==0.0 && v1.startMs>0 && v1.Contains(1850));
    // 跳转：回退到前面时重新选页，不计翻页。
    const int flips=pages.Flips();
    v=pages.Update(*tl,30000,2,PlayheadMode::Page);
    CHECK(v.Contains(30000) && pages.Flips()==flips);
    // 滚动模式：播放头固定在 30%。
    v=pages.Update(*tl,50000,2,PlayheadMode::Scroll);
    CHECK(std::fabs((50000-v.startMs)/v.lengthMs-kScrollAnchor)<1e-9);
    SweepPages(*tl,"120BPM 合成");
    // 无节拍信息：按秒。
    auto plain=Build(Words({0x15021718,op::Time,0,op::ChangeField,1,op::Time,9000000,op::PvEnd,op::End}));
    CHECK(plain->beats.empty() && PageLengthMs(*plain,0,2)==8000.0);
    SweepPages(*plain,"无节拍合成");
    // 网格：8 s 视窗内 4 条小节线、16 条拍线。
    int bars=0,beats=0;
    ForEachGridLine(*tl,ViewWindow{0,8000},[&](double,bool isBar,int){++beats;if(isBar) ++bars;});
    CHECK(bars==4 && beats==16);
}

// 参数 dirs 为 .dsc 目录；逐个文件解析，要求完整解析到 END、无剩余字节，并检查归约与翻页不变量。
static void TestCorpus(const std::vector<fs::path>& dirs) {
    int files=0,ok=0,withBeats=0;size_t events=0;
    std::map<std::string,int> errors;
    std::map<int,long long> opcodeHistogram;
    for(const auto& dir:dirs) {
        if(!fs::is_directory(dir)) {std::printf("%s %s\n",u8s("失败：目录不存在"),dir.string().c_str());++failures;continue;}
        for(const auto& entry:fs::recursive_directory_iterator(dir)) {
            if(!entry.is_regular_file() || entry.path().extension()!=".dsc") continue;
            ++files;
            std::ifstream in(entry.path(),std::ios::binary);
            std::vector<char> bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
            auto script=std::make_shared<DscScript>();
            const bool parsed=ParseDsc(bytes.data(),bytes.size(),*script);
            // 文件末尾可能有 4 字节对齐以外的填充：要求 END 之后只剩 0。
            bool tailZero=true;
            for(size_t i=script->consumedBytes;i<bytes.size();++i) if(bytes[i]!=0) tailZero=false;
            if(parsed && tailZero) ++ok;
            else {
                const std::string key=script->error.empty()?"END 之后有非零数据":script->error.substr(0,script->error.find("，"));
                if(errors[key]++<5) std::printf("%s %s: %s\n",u8s("解析失败："),entry.path().string().c_str(),script->error.c_str());
            }
            events+=script->events.size();
            for(const auto& e:script->events) ++opcodeHistogram[e.opcode];
            auto tl=BuildTimeline(script);
            if(!tl->beats.empty()) ++withBeats;
            // 抽样做翻页不变量检查（每 25 个文件一个），控制总耗时。
            if(files%25==1) SweepPages(*tl,entry.path().filename().string().c_str());
        }
    }
    std::printf("%s files=%d ok=%d events=%zu bar_time_set=%d\n",u8s("全量解析："),files,ok,events,withBeats);
    for(const auto& [k,v]:errors) std::printf("  %s %s: %d\n",u8s("失败原因"),k.c_str(),v);
    int unconfirmedUsed=0;
    for(const auto& [opc,count]:opcodeHistogram) if(FtOpcode(opc)->status!=SemanticStatus::Implemented) {
        std::printf("  %s %s x%lld\n",u8s("语义未确认但出现过："),FtOpcode(opc)->name,count);++unconfirmedUsed;
    }
    std::printf("  %s %zu / %d\n",u8s("出现过的 opcode 种类："),opcodeHistogram.size(),kFtOpcodeCount);
    CHECK(files>0);
    CHECK(ok==files);
}

int main(int argc,char** argv) {
    TestOpcodeTable();
    TestParse();
    TestParseErrors();
    TestViewport();
    std::vector<fs::path> dirs;
    for(int i=1;i<argc;++i) dirs.emplace_back(std::u8string(reinterpret_cast<const char8_t*>(argv[i])));
    if(!dirs.empty()) TestCorpus(dirs);
    if(failures) {std::printf("%s %d\n",u8s("dsc_core 验收失败，项数："),failures);return 1;}
    std::printf("%s\n",u8s("dsc_core 验收通过。"));
    return 0;
}
