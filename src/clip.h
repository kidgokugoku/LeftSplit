#pragma once
#include "layout.h"
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")

namespace ls {
inline bool leftBar(HWND bar, RECT& rect, MONITORINFO& mi) {
    if (!bar || !IsWindowVisible(bar) || !GetWindowRect(bar,&rect)) return false;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(bar, MONITOR_DEFAULTTONULL),&mi)) return false;
    RECT m=mi.rcMonitor;
    return rect.left==m.left && rect.right>rect.left && rect.right-rect.left<(m.right-m.left)/4
        && rect.bottom-rect.top>(m.bottom-m.top)*3/4;
}

// Only change the primary work area when it exactly matches the width
// reserved by this taskbar. Never write a persistent display setting.
struct WorkArea {
    RECT saved{}, expanded{};
    bool changed=false;
    bool release() {
        if (!changed) return true;
        RECT now{};
        if (!SystemParametersInfoW(SPI_GETWORKAREA,0,&now,0)) return false;
        if (EqualRect(&now,&expanded) && !SystemParametersInfoW(SPI_SETWORKAREA,0,&saved,0))
            return false;
        changed=false;
        return true;
    }
    void expand(HWND bar) {
        RECT r{};
        MONITORINFO mi{};
        if (!leftBar(bar,r,mi) || !(mi.dwFlags & MONITORINFOF_PRIMARY)) return;
        if (changed && EqualRect(&mi.rcWork,&expanded)) return;
        if (mi.rcWork.left!=r.right) return;
        saved=expanded=mi.rcWork;
        expanded.left=r.left;
        // A global WM_SETTINGCHANGE notification makes Explorer reserve the
        // same strip again on Windows 11 26H2. Only change session geometry.
        changed=!!SystemParametersInfoW(SPI_SETWORKAREA,0,&expanded,0);
    }
};

class Clip {
    static constexpr wchar_t mark[]=L"LeftSplit.Native.1";
    HWND target=nullptr;
    HRGN original=nullptr;
    RECT previous{};
    WorkArea area;
public:
    static bool recover(HWND bar) {
        // A marker survives an unexpected exit but not a new Explorer HWND.
        HANDLE owner = bar ? GetPropW(bar,mark) : nullptr;
        if (!owner) return true;
        if (!SetWindowRgn(bar,nullptr,TRUE)) return false;
        RECT r{};
        MONITORINFO mi{};
        if (reinterpret_cast<UINT_PTR>(owner)==2 && leftBar(bar,r,mi) &&
            (mi.dwFlags & MONITORINFOF_PRIMARY) && mi.rcWork.left==r.left) {
            mi.rcWork.left=r.right;
            if (!SystemParametersInfoW(SPI_SETWORKAREA,0,&mi.rcWork,0)) return false;
        }
        RemovePropW(bar,mark);
        return true;
    }
    bool clear() {
        bool restored=area.release();
        if (target && IsWindow(target) && GetPropW(target,mark)) {
            RECT r{};
            bool same=GetWindowRect(target,&r) && EqualRect(&r,&previous);
            if (!SetWindowRgn(target,same?original:nullptr,TRUE)) return false;
            if (same) original=nullptr;
            if (!restored) return false;
            RemovePropW(target,mark);
        }
        target=nullptr;
        if (original) DeleteObject(original);
        original=nullptr;
        return restored;
    }
    ~Clip() {
        clear();
        if (original) DeleteObject(original);
    }
    bool apply(HWND bar,RECT bounds,Layout layout,bool hidden,bool overlay) {
        if (bar!=target || !EqualRect(&bounds,&previous)) {
            if (!clear() || !recover(bar)) return false;
            if (!SetPropW(bar,mark,reinterpret_cast<HANDLE>(1))) return false;
            target=bar;
            previous=bounds;
            original=CreateRectRgn(0,0,0,0);
            int kind=original?GetWindowRgn(bar,original):ERROR;
            if (kind==ERROR) {
                if (original) DeleteObject(original);
                original=nullptr;
            }
        }
        HRGN desired=layout.region(hidden);
        if (!desired) return false;
        HRGN current=CreateRectRgn(0,0,0,0);
        bool same=current && GetWindowRgn(bar,current)!=ERROR && EqualRgn(current,desired);
        if (current) DeleteObject(current);
        bool success=same || SetWindowRgn(bar,desired,TRUE);
        // On success SetWindowRgn takes ownership.
        if (same || !success) DeleteObject(desired);
        if (!success) return false;
        if (overlay) area.expand(bar); else if (!area.release()) return false;
        SetPropW(bar,mark,reinterpret_cast<HANDLE>(area.changed?2ull:1ull));
        return true;
    }
};
} // namespace ls
