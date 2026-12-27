#include <windows.h>
#include <cstdio>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
int result=1;
constexpr wchar_t name[]=L"LeftSplit Edge Check";
LRESULT CALLBACK fixture(HWND w,UINT msg,WPARAM a,LPARAM b) {
    static ULONGLONG trigger=0, start=0;
    static bool recorded=false;
    static HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    switch(msg) {
    case WM_CREATE:
        start=GetTickCount64();
        SetTimer(w,1,30,nullptr);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        auto dc=BeginPaint(w,&ps);
        RECT left{0,0,4,64};
        FillRect(dc,&left,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        SetBkMode(dc,TRANSPARENT);
        RECT text{8,4,242,60};
        DrawTextW(dc,recorded?L"Edge OK  |  Finish":L"LeftSplit   |   Edge test",-1,&text,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
        EndPaint(w,&ps);
        return 0;
    }
    case WM_TIMER: {
        ULONGLONG now=GetTickCount64();
        POINT p{};
        GetCursorPos(&p);
        if (p.x>=0 && p.x<=1 && !trigger) trigger=now;
        if (now-start>60000) DestroyWindow(w);
        else if (trigger && !recorded) {
            HRGN r=CreateRectRgn(0,0,0,0);
            int kind=GetWindowRgn(bar,r);
            RECT bounds{};
            GetWindowRect(bar,&bounds);
            int x=(bounds.right-bounds.left)/2, h=bounds.bottom-bounds.top;
            if (kind==COMPLEXREGION && PtInRegion(r,x,20) && PtInRegion(r,x,h-20)
                && !PtInRegion(r,x,h/2)) {
                printf("edge reveal delay=%llums\n",now-trigger);
                recorded=true;
                result=0;
                InvalidateRect(w,nullptr,TRUE);
            }
            DeleteObject(r);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: if (LOWORD(b)>60) DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=name;
    wc.hbrBackground=GetSysColorBrush(COLOR_WINDOW);
    wc.lpfnWndProc=fixture;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassW(&wc);
    int top=(GetSystemMetrics(SM_CYSCREEN)-64)/2;
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_APPWINDOW,name,name,WS_POPUP,0,top,250,64,
        nullptr,nullptr,wc.hInstance,nullptr);
    if (!w) return 2;
    ShowWindow(w,SW_SHOWNOACTIVATE);
    MSG m;
    while (GetMessageW(&m,nullptr,0,0)>0) DispatchMessageW(&m);
    return result;
}
