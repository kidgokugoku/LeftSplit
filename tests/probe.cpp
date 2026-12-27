#include "../src/observe.h"
#include <shellapi.h>
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"shell32.lib")
int main(int argc, char**) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND w = FindWindowW(L"Shell_TrayWnd", nullptr);
    RECT r{};
    if (!w || !GetWindowRect(w, &r)) return 2;
    POINT cursor{};
    bool mouse=GetCursorPos(&cursor) && cursor.x>=r.left && cursor.x<r.right+3 &&
               cursor.y>=r.top && cursor.y<r.bottom;
    printf("edge hovered=%d taskbar focused=%d\n", mouse, GetForegroundWindow()==w);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTOPRIMARY),&mi);
    APPBARDATA ad{sizeof(ad)};
    auto state = SHAppBarMessage(ABM_GETSTATE, &ad);
    printf("tray=%p dpi=%u [%ld %ld %ld %ld], monitor=%ld,%ld work=%ld,%ld state=%llu\n",
      w, GetDpiForWindow(w),r.left,r.top,r.right,r.bottom,mi.rcMonitor.left,mi.rcMonitor.top,
      mi.rcWork.left,mi.rcWork.top,state);
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 3;
    ls::Sample s{};
    bool ok = false;
    {
        ls::Observer o;
        auto before=GetTickCount64();
        ok=o.inspect(w,r,s,argc>1?nullptr:stdout);
        printf("detected=%d appsEnd=%d trayStart=%d time=%llums\n",ok,s.appsEnd,s.trayStart,GetTickCount64()-before);
    }
    CoUninitialize();
    HRGN h = CreateRectRgn(0,0,0,0);
    int kind=GetWindowRgn(w,h);
    printf("region=%d ",kind);
    int x=(r.right-r.left)/2;
    int ys[]={18,s.appsEnd-15,(s.appsEnd+s.trayStart)/2,s.trayStart+15,int(r.bottom-r.top)-18};
    for(int y:ys){
        bool own=GetAncestor(WindowFromPoint({r.left+x,r.top+y}),GA_ROOT)==w;
        printf("y%d[clip:%d,hit:%d] ",y,PtInRegion(h,x,y),own);
    }
    printf("\n");
    DeleteObject(h);
    return ok?0:1;
}
