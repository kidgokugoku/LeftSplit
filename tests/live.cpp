#include "../src/observe.h"
#include <cstdio>
#pragma comment(lib,"gdi32.lib")

// Brief, non-activating window that participates in the taskbar. Its strip
// behind the gap also provides a known solid color for a compositor test.
namespace {
constexpr COLORREF paint=RGB(209,54,131);
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b) {
    if (msg==WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(w,&ps);
        HBRUSH brush=CreateSolidBrush(paint);
        FillRect(dc,&ps.rcPaint,brush);
        DeleteObject(brush);
        EndPaint(w,&ps);
        return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
void pump(DWORD ms) {
    ULONGLONG until=GetTickCount64()+ms;
    while (GetTickCount64()<until) {
        MSG m;
        while (PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&m);
        Sleep(10);
    }
}
struct State {
    int app=0, tray=0, topEnd=0, bottomStart=0;
};
State check(HWND bar,RECT r,ls::Observer& ui) {
    ls::Sample s{};
    ui.read(bar,r,s);
    HRGN h=CreateRectRgn(0,0,0,0);
    GetWindowRgn(bar,h);
    int x=(r.right-r.left)/2, i=0, j=r.bottom-r.top;
    while(i<j && PtInRegion(h,x,i)) ++i;
    while(j>i && PtInRegion(h,x,j-1)) --j;
    DeleteObject(h);
    std::printf("last app = %d, tray = %d ; actual gap = [%d, %d)\n",s.appsEnd,s.trayStart,i,j);
    return {s.appsEnd,s.trayStart,i,j};
}
}
int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    RECT r{};
    if (!bar || !GetWindowRect(bar,&r) || r.left!=0 || r.right>200 ||
        FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return 2;
    bool passed=false;
    {
        ls::Observer ui;
        State first=check(bar,r,ui);
        if (!first.app || first.bottomStart-first.topEnd<140) return 3;
        WNDCLASSW wc{};
        wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"LeftSplit.DisplayTest";
        wc.lpfnWndProc=proc;
        RegisterClassW(&wc);
        int y=r.top+(first.app+first.tray)/2;
        HWND test=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"LeftSplit Test",WS_POPUP,
            r.left, y-40, r.right-r.left,80,nullptr,nullptr,wc.hInstance,nullptr);
        if (!test) return 4;
        ShowWindow(test,SW_SHOWNOACTIVATE);
        UpdateWindow(test);
        pump(880);
        State second=check(bar,r,ui);
        POINT pt{(r.left+r.right)/2,y};
        bool hit=WindowFromPoint(pt)==test;
        HDC dc=GetDC(nullptr);
        bool visible=GetPixel(dc,pt.x,pt.y)==paint;
        ReleaseDC(nullptr,dc);
        std::printf("gap routes input to test window = %d, test color visible in gap = %d\n",hit,visible);
        DestroyWindow(test);
        pump(930);
        State last=check(bar,r,ui);
        passed=second.app>first.app && second.topEnd>=second.app && second.bottomStart<=second.tray &&
            last.app==first.app && first.topEnd==last.topEnd && hit && visible;
    }
    CoUninitialize();
    return passed?0:1;
}
