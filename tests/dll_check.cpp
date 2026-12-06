// 非游戏宿主加载检查：在普通进程中加载插件 DLL，确认 DML 导出齐全，且因构建身份不符自动停用（不读原生地址）、不崩溃。
// 用法：DllCheck <DivaDSCTimeline.dll>
#include <Windows.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

int wmain(int argc,wchar_t** argv) {
    if(argc<2) {std::printf("usage: DllCheck <DivaDSCTimeline.dll>\n");return 2;}
    const std::wstring dll=argv[1];
    const std::wstring log=dll.substr(0,dll.find_last_of(L"\\/"))+L"\\DivaDSCTimeline.log";
    DeleteFileW(log.c_str());
    HMODULE m=LoadLibraryW(dll.c_str());
    if(!m) {std::printf("LoadLibrary failed: %lu\n",GetLastError());return 1;}
    const char* names[]={"Init","PostInit","D3DInit","OnFrame","OnResize"};
    for(const char* n:names) if(!GetProcAddress(m,n)) {std::printf("missing export %s\n",n);return 1;}
    reinterpret_cast<void(*)()>(GetProcAddress(m,"Init"))();
    reinterpret_cast<void(*)()>(GetProcAddress(m,"PostInit"))();
    // 未初始化图形时 OnFrame 必须直接返回。
    reinterpret_cast<void(*)(void*)>(GetProcAddress(m,"OnFrame"))(nullptr);
    std::string text;
    for(int i=0;i<40 && text.find("PE")==std::string::npos && text.find("TimeDateStamp")==std::string::npos;++i) {
        Sleep(50);
        std::ifstream f(log,std::ios::binary);std::stringstream ss;ss<<f.rdbuf();text=ss.str();
    }
    const bool refused=text.find("\xE4\xB8\x8D\xE5\x8C\xB9\xE9\x85\x8D\xEF\xBC\x8C\xE6\x8F\x92\xE4\xBB\xB6\xE5\x81\x9C\xE7\x94\xA8")!=std::string::npos; // "不匹配，插件停用"
    const bool compared=text.find("DSC")!=std::string::npos && text.find("ReDIVA")!=std::string::npos;
    std::printf("log %zu bytes; refused=%d; opcode table read=%d\n",text.size(),refused,compared);
    return refused && !compared?0:1;
}
