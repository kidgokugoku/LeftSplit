#pragma once
#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#pragma comment(lib,"advapi32.lib")
namespace ls {
constexpr wchar_t options[]=L"Software\\LeftSplit";
constexpr wchar_t runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t caption[]=L"LeftSplit · 左侧分段任务栏";
constexpr UINT trayMessage=WM_APP+15;
enum Choice : UINT { Pause=11, Auto, Login, Settings, Quit, Enable, Always, Reveal, Menu, Refresh };

inline bool pref() {
    DWORD v=0, bytes=sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER,options,L"AutoHide",RRF_RT_REG_DWORD,nullptr,&v,&bytes)==ERROR_SUCCESS && v==1;
}
inline void savePref(bool enabled) {
    DWORD v=enabled;
    RegSetKeyValueW(HKEY_CURRENT_USER,options,L"AutoHide",REG_DWORD,&v,sizeof(v));
}
inline bool login(bool change) {
    wchar_t path[MAX_PATH]{}, value[MAX_PATH+32]{}, actual[MAX_PATH+32]{};
    if (GetModuleFileNameW(nullptr,path,MAX_PATH)>=MAX_PATH) return false;
    StringCchPrintfW(value,ARRAYSIZE(value),L"\"%s\" /login",path);
    DWORD bytes=sizeof(actual);
    auto err=RegGetValueW(HKEY_CURRENT_USER,runKey,L"LeftSplit",RRF_RT_REG_SZ,nullptr,actual,&bytes);
    bool on=err==ERROR_SUCCESS && !_wcsicmp(actual,value);
    if (!change) return on;
    if (on) err=RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"LeftSplit");
    else if (err==ERROR_FILE_NOT_FOUND)
        err=RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"LeftSplit",REG_SZ,value,
                            static_cast<DWORD>((wcslen(value)+1)*sizeof(wchar_t)));
    else err=ERROR_ALREADY_EXISTS;
    if (err!=ERROR_SUCCESS)
        MessageBoxW(nullptr,L"无法修改登录启动项。请确认是否有另一份 LeftSplit。",caption,MB_OK|MB_ICONWARNING);
    return err==ERROR_SUCCESS;
}
inline void settings() {
    ShellExecuteW(nullptr,L"open",L"ms-settings:taskbar",nullptr,nullptr,SW_SHOWNORMAL);
}
class Tray {
    NOTIFYICONDATAW data{};
public:
    explicit Tray(HWND w) {
        data.cbSize=sizeof(data);
        data.hWnd=w;
        data.uID=1;
        data.uCallbackMessage=trayMessage;
        data.uFlags=NIF_ICON | NIF_MESSAGE | NIF_TIP;
        data.hIcon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),
            IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR));
        StringCchCopyW(data.szTip,ARRAYSIZE(data.szTip),caption);
        add();
    }
    void add() { Shell_NotifyIconW(NIM_ADD,&data); }
    ~Tray() {
        Shell_NotifyIconW(NIM_DELETE,&data);
        if (data.hIcon) DestroyIcon(data.hIcon);
    }
    UINT menu(bool paused, bool automatic, bool ready) {
        HMENU m=CreatePopupMenu();
        if (!m) return 0;
        AppendMenuW(m,MF_DISABLED,0,paused?L"LeftSplit   ·   已暂停":
            ready?L"LeftSplit   ·   左侧分段":L"LeftSplit   ·   等待左侧空白");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,paused?MF_UNCHECKED:MF_CHECKED,Pause,L"分割任务栏");
        AppendMenuW(m,automatic?MF_CHECKED:MF_UNCHECKED,Auto,L"自动隐藏");
        AppendMenuW(m,login(false)?MF_CHECKED:MF_UNCHECKED,Login,L"登录时启动");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,Settings,L"打开系统任务栏设置");
        AppendMenuW(m,MF_STRING,Quit,L"退出并取消分割");
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(data.hWnd);
        UINT result=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,data.hWnd,nullptr);
        PostMessageW(data.hWnd,WM_NULL,0,0);
        DestroyMenu(m);
        return result;
    }
};
} // namespace ls
