#include "observe.h"
#include "clip.h"
#include "tray.h"
#include <atomic>

namespace {
using namespace ls;
constexpr wchar_t wndClass[]=L"LeftSplit.Native.Controller";
constexpr UINT sampled=WM_APP+16, command=WM_APP+17;
constexpr UINT_PTR debounce=1, fallback=2, edge=3;
const UINT shell=RegisterWindowMessageW(L"SHELLHOOK");
const UINT created=RegisterWindowMessageW(L"TaskbarCreated");

struct Result {
    HWND bar{};
    RECT bounds{};
    Layout shape{};
};

// UIA calls can block on a busy Explorer. They never run on the thread
// handling the tray menu, restoring the desktop or checking the edge.
class Reader {
    HWND host;
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    std::atomic<bool> stopping{false};
    HANDLE thread=nullptr;
    SRWLOCK guard=SRWLOCK_INIT;
    Result latest{};
    static DWORD WINAPI start(void* arg) {
        auto& self=*static_cast<Reader*>(arg);
        if (FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return 1;
        {
            Observer observer;
            while (WaitForSingleObject(self.wake,INFINITE)==WAIT_OBJECT_0 && !self.stopping) {
                Result result;
                result.bar=FindWindowW(L"Shell_TrayWnd",nullptr);
                MONITORINFO mi{};
                RECT& r=result.bounds;
                Sample s;
                if (leftBar(result.bar,r,mi)) {
                    int w=r.right-r.left, h=r.bottom-r.top;
                    bool measured=observer.read(result.bar,r,s);
                    if (measured) result.shape=Layout::measure(w,h,
                        s.appsEnd,s.trayStart,GetDpiForWindow(result.bar));
                    // A crowded but recognizable taskbar can still auto-hide.
                    if (!result.shape.valid() && (s.packed || measured)) result.shape={w,h};
                }
                if (self.stopping) break;
                AcquireSRWLockExclusive(&self.guard);
                self.latest=result;
                ReleaseSRWLockExclusive(&self.guard);
                PostMessageW(self.host,sampled,0,0);
            }
        }
        CoUninitialize();
        return 0;
    }
public:
    explicit Reader(HWND w):host(w) {
        if (wake) thread=CreateThread(nullptr,0,start,this,0,nullptr);
    }
    void request() { if (wake) SetEvent(wake); }
    Result snapshot() {
        AcquireSRWLockShared(&guard);
        auto value=latest;
        ReleaseSRWLockShared(&guard);
        return value;
    }
    ~Reader() {
        stopping=true;
        request();
        if (thread) {
            WaitForSingleObject(thread,INFINITE);
            CloseHandle(thread);
        }
        if (wake) CloseHandle(wake);
    }
};

class Controller {
    HWND host;
    Tray tray;
    Reader reader;
    Clip clip;
    Result current{};
    Hover pointer{};
    bool hover=pref(), paused=false, showing=false;
    void reset() {
        KillTimer(host,edge);
        current={};
        pointer={};
        clip.clear();
    }
    void later(UINT ms=230) {
        if (!paused) SetTimer(host,debounce,ms,nullptr);
    }
    void paint() {
        if (!current.bar) return;
        RECT r{};
        MONITORINFO mi{};
        if (!leftBar(current.bar,r,mi) || !EqualRect(&r,&current.bounds) ||
            !clip.apply(current.bar,r,current.shape,hover && pointer.hidden,hover)) {
            reset();
            later(1500);
        }
    }
    void update(Result result) {
        if (paused) return;
        if (!result.shape.valid() || (!result.shape.split() && !hover)) {
            reset();
            return;
        }
        if (result.bar!=current.bar || !EqualRect(&result.bounds,&current.bounds)) {
            reset();
            pointer.show(GetTickCount64());
            if (hover) SetTimer(host,edge,95,nullptr);
        }
        current=result;
        paint();
    }
    void select(UINT id) {
        switch(id) {
        case Pause: case Enable:
            paused=(id==Pause);
            if (paused) reset();
            else reader.request();
            break;
        case Auto: case Always:
            hover=(id==Auto);
            savePref(hover);
            paused=false;
            pointer.show(GetTickCount64());
            if (hover) SetTimer(host,edge,95,nullptr);
            else KillTimer(host,edge);
            paint();
            reader.request();
            break;
        case Reveal:
            pointer.show(GetTickCount64());
            paint();
            reader.request();
            break;
        case Refresh: if (!paused) reader.request(); break;
        case Login: login(true); break;
        case Settings: settings(); break;
        case Quit: DestroyWindow(host); break;
        case Menu:
            if (showing) break;
            showing=true;
            {
                auto action=tray.menu(paused,hover,current.shape.split());
                if (action==Pause && !paused) select(Pause);
                else if (action==Pause) select(Enable);
                else if (action==Auto && hover) select(Always);
                else if (action) select(action);
            }
            showing=false;
            break;
        }
    }
public:
    explicit Controller(HWND w):host(w),tray(w),reader(w) {
        RegisterShellHookWindow(w);
        SetTimer(w,fallback,8000,nullptr);
        reader.request();
        later(900);
    }
    LRESULT handle(UINT msg,WPARAM a,LPARAM b) {
        if (msg==shell && shell) {
            if (a==HSHELL_WINDOWCREATED || a==HSHELL_WINDOWDESTROYED ||
                a==HSHELL_WINDOWREPLACED || a==HSHELL_WINDOWREPLACING) later();
            return 0;
        }
        if (msg==created && created) {
            reset();
            tray.add();
            later(900);
            return 0;
        }
        switch(msg) {
        case command: select(static_cast<UINT>(a)); return 0;
        case trayMessage:
            if (b==WM_RBUTTONUP || b==WM_LBUTTONUP || b==WM_CONTEXTMENU || b==NIN_KEYSELECT)
                select(Menu);
            return 0;
        case WM_TIMER:
            if (a==debounce || a==fallback) {
                if (a==debounce) KillTimer(host,debounce);
                if (!paused) reader.request();
            } else if (a==edge && hover && current.bar && !showing) {
                POINT p{};
                if (GetCursorPos(&p) && pointer.tick(current.bounds,p,
                    GetForegroundWindow()==current.bar,GetTickCount64())) paint();
            }
            return 0;
        case sampled: update(reader.snapshot()); return 0;
        case WM_DISPLAYCHANGE:
            reset();
            later(450);
            return 0;
        case WM_SETTINGCHANGE: case WM_POWERBROADCAST: case WM_THEMECHANGED:
            later(400);
            break;
        case WM_ENDSESSION:
            if (a) reset();
            return 0;
        case WM_DESTROY:
            paused=true;
            reset();
            DeregisterShellHookWindow(host);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(host,msg,a,b);
    }
};

LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM a,LPARAM b) {
    auto controller=reinterpret_cast<Controller*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if (controller) return controller->handle(msg,a,b);
    return DefWindowProcW(w,msg,a,b);
}
UINT action(const wchar_t* s) {
    if (!_wcsicmp(s,L"/exit")) return Quit;
    if (!_wcsicmp(s,L"/pause")) return Pause;
    if (!_wcsicmp(s,L"/resume")) return Enable;
    if (!_wcsicmp(s,L"/auto")) return Auto;
    if (!_wcsicmp(s,L"/always")) return Always;
    if (!_wcsicmp(s,L"/show")) return Reveal;
    if (!_wcsicmp(s,L"/refresh")) return Refresh;
    return 0;
}
}

int WINAPI wWinMain(HINSTANCE module,HINSTANCE,LPWSTR arg,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    UINT op=action(arg);
    bool quiet=!_wcsicmp(arg,L"/login");
    HANDLE lock=CreateMutexW(nullptr,TRUE,L"Local\\LeftSplit.Native.1");
    if (!lock) return 1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND running=FindWindowW(wndClass,nullptr);
        if (running && !quiet) {
            if (!op) {
                DWORD pid=0;
                GetWindowThreadProcessId(running,&pid);
                AllowSetForegroundWindow(pid);
            }
            PostMessageW(running,command,op?op:Menu,0);
        }
        return 0;
    }
    HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    Clip::recover(bar);
    if (op==Quit || op==Pause) return 0;
    RECT r{};
    MONITORINFO mi{};
    if (!quiet && !leftBar(bar,r,mi)) {
        if (MessageBoxW(nullptr,
            L"请在“任务栏行为”中将任务栏位置设为“左侧”，图标对齐设为“顶部”。\n"
            L"LeftSplit 会在检测到左侧任务栏后自动分段。\n\n现在打开系统设置吗？",
            caption,MB_YESNO|MB_ICONINFORMATION)!=IDYES) return 0;
        settings();
    }
    WNDCLASSW wc{};
    wc.hInstance=module;
    wc.lpfnWndProc=windowProc;
    wc.lpszClassName=wndClass;
    if (!RegisterClassW(&wc)) return 2;
    HWND host=CreateWindowExW(WS_EX_TOOLWINDOW,wndClass,caption,WS_POPUP,0,0,0,0,
                             nullptr,nullptr,module,nullptr);
    if (!host) return 3;
    {
        Controller controller(host);
        SetWindowLongPtrW(host,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&controller));
        if (op) PostMessageW(host,command,op,0);
        MSG msg{};
        while (GetMessageW(&msg,nullptr,0,0)>0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    ReleaseMutex(lock);
    CloseHandle(lock);
    return 0;
}
