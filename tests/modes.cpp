#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"gdi32.lib")
HWND bar;
ULONGLONG t;
int lastCode=-1;
void sample() {
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(bar,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT r{};
    GetWindowRect(bar,&r);
    HRGN h = CreateRectRgn(0,0,0,0);
    int kind=GetWindowRgn(bar,h);
    POINT pt{r.left+20,r.top+25};
    int hit=GetAncestor(WindowFromPoint(pt),GA_ROOT)==bar;
    DeleteObject(h);
    int marker=static_cast<int>(reinterpret_cast<UINT_PTR>(GetPropW(bar,L"LeftSplit.Native.1")));
    int code=marker+hit*10+kind*100+mi.rcWork.left*1000;
    if (code!=lastCode) {
        printf("+%llums region=%d hit=%d work=%ld mark=%d x=%ld\n",GetTickCount64()-t,
            kind,hit,mi.rcWork.left,marker,r.left);
        lastCode=code;
    }
}
void wait(int n) {
    for (auto begin=GetTickCount64(); GetTickCount64()-begin<static_cast<ULONGLONG>(n);) {
        sample();
        Sleep(20);
    }
}
void set(LPCWSTR opt) {
    STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
    WCHAR line[200];
    swprintf_s(line,L"LeftSplit.exe %s",opt);
    printf("+%llums %ls\n",GetTickCount64()-t,opt);
    if(CreateProcessW(L".\\LeftSplit.exe",line,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
}
int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    if (!bar || !FindWindowW(L"LeftSplit.Native.Controller",nullptr)) return 2;
    t=GetTickCount64();
    sample();
    set(L"/auto"); wait(2100);
    set(L"/show"); wait(2000);
    set(L"/always"); wait(1600);
    lastCode=-1;
    sample();
    return 0;
}
