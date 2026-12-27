#pragma once

#include <windows.h>
#include <ole2.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <vector>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")

namespace ls {
struct Sample {
    int appsEnd = 0;
    int trayStart = 0;
    bool packed = false;
};

namespace observation {
// Union the occupied rows. Providers can report both a control and several
// nested glyphs with partially overlapping bounds, in arbitrary order.
class Rows {
    struct Band { int top, bottom; };
    RECT bounds;
    int width, height, lastApp = 0, firstTray;
    std::vector<Band> bands;

public:
    explicit Rows(const RECT& r) : bounds(r), width(r.right - r.left),
        height(r.bottom - r.top), firstTray(height) {}

    void add(const RECT& screen, CONTROLTYPEID type, const wchar_t* cls) {
        RECT r;
        if (!IntersectRect(&r, &screen, &bounds)) return;
        const int y = r.top - bounds.top, end = r.bottom - bounds.top;
        const bool tray = wcsstr(cls, L"SystemTray") || wcsstr(cls, L"NotifyIcon")
            || wcsstr(cls, L"TrayNotifyWnd") || wcsstr(cls, L"TrayClock")
            || wcsstr(cls, L"ClockButton") || wcsstr(cls, L"ChevronIcon");
        const bool app = wcsstr(cls, L"TaskListButton") || wcsstr(cls, L"TaskbarButton");
        // Ignore the background, full-length task list and structural panes.
        // An unrecognized actionable control is still occupied space.
        if (tray && y >= height / 3) {
            firstTray = (std::min)(firstTray, y);
        } else if (app) {
            lastApp = (std::max)(lastApp, end);
        } else if (type != UIA_ButtonControlTypeId && type != UIA_SplitButtonControlTypeId
            && type != UIA_ListItemControlTypeId && type != UIA_MenuItemControlTypeId
            && type != UIA_CheckBoxControlTypeId && type != UIA_EditControlTypeId
            && type != UIA_TabItemControlTypeId && !wcsstr(cls, L"Button")
            && !wcsstr(cls, L"IconView")) {
            if (end - y > width * 2 || (type != UIA_CustomControlTypeId
                && type != UIA_TextControlTypeId && type != UIA_ImageControlTypeId)) return;
        }
        bands.push_back({y, end});
    }

    bool result(Sample& out) {
        out = {};
        if (width <= 0 || height <= 3 * width || bands.size() < 2) return false;
        std::sort(bands.begin(), bands.end(), [](Band a, Band b) { return a.top < b.top; });
        if (bands.front().top > width) return false; // Still centered or loading
        int end = 0;
        Sample best;
        for (const Band& b : bands) {
            // Positive identifications constrain both ends. For providers
            // exposing only generic buttons, use the largest interior gap.
            if (end > 0 && end >= lastApp && b.top <= firstTray &&
                b.top - end > best.trayStart - best.appsEnd) best = {end, b.top};
            end = (std::max)(end, b.bottom);
        }
        if (end >= height-width && firstTray < height && lastApp > 0 &&
            firstTray-lastApp < width/2) out.packed = true;
        if (end < height - width || best.trayStart < height / 3 ||
            (firstTray == height && best.trayStart < height / 2) ||
            best.trayStart - best.appsEnd < width / 2) return false;
        out = best;
        return true;
    }
};
} // namespace observation

// Use on a single COM MTA worker. Fetch the taskbar subtree once per sample.
// No per-button cross-process calls or user-provided names are needed.
class Observer {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    Ptr<IUIAutomation2> uia;
    Ptr<IUIAutomationCacheRequest> cache;

    bool init() {
        if (cache) return true;
        if (!uia && FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr,
                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(uia.GetAddressOf())))) return false;
        uia->put_ConnectionTimeout(800);
        uia->put_TransactionTimeout(1200);
        Ptr<IUIAutomationCacheRequest> request;
        Ptr<IUIAutomationCondition> raw;
        if (FAILED(uia->CreateCacheRequest(&request)) ||
            FAILED(uia->get_RawViewCondition(&raw)) ||
            FAILED(request->put_TreeFilter(raw.Get())) ||
            FAILED(request->put_TreeScope(TreeScope_Subtree)) ||
            FAILED(request->put_AutomationElementMode(AutomationElementMode_None)) ||
            FAILED(request->AddProperty(UIA_BoundingRectanglePropertyId)) ||
            FAILED(request->AddProperty(UIA_ControlTypePropertyId)) ||
            FAILED(request->AddProperty(UIA_ClassNamePropertyId))) return false;
        cache = request;
        return true;
    }

    static bool walk(IUIAutomationElement* node, observation::Rows& rows, FILE* log, int depth) {
        if (depth > 48) return false;
        RECT r{};
        CONTROLTYPEID type = 0;
        BSTR cls = nullptr;
        node->get_CachedClassName(&cls);
        node->get_CachedControlType(&type);
        if (SUCCEEDED(node->get_CachedBoundingRectangle(&r))) {
            if (log) std::fprintf(log, "%*s%ld %ls [%ld,%ld,%ld,%ld]\n",
                depth, "", static_cast<long>(type), cls ? cls : L"", r.left, r.top, r.right, r.bottom);
            rows.add(r, type, cls ? cls : L"");
        }
        SysFreeString(cls);
        Ptr<IUIAutomationElementArray> children;
        if (FAILED(node->GetCachedChildren(&children))) return false;
        if (!children) return true;
        int count = 0;
        if (FAILED(children->get_Length(&count))) return false;
        for (int i = 0; i < count; ++i) {
            Ptr<IUIAutomationElement> child;
            if (FAILED(children->GetElement(i, &child)) || !child ||
                !walk(child.Get(), rows, log, depth + 1)) return false;
        }
        return true;
    }

public:
    bool inspect(HWND bar, const RECT& bounds, Sample& out, FILE* log) {
        out = {};
        if (!bar || !init()) return false;
        Ptr<IUIAutomationElement> root;
        const HRESULT hr = uia->ElementFromHandleBuildCache(bar, cache.Get(), &root);
        if (FAILED(hr) || !root) {
            if (log) std::fprintf(log, "UIA: 0x%08lX\n", static_cast<unsigned long>(hr));
            return false;
        }
        observation::Rows rows(bounds);
        if (!walk(root.Get(), rows, log, 0)) return false;
        RECT tray{};
        HWND notify = FindWindowExW(bar, nullptr, L"TrayNotifyWnd", nullptr);
        if (notify && IsWindowVisible(notify) && GetWindowRect(notify, &tray))
            rows.add(tray, UIA_PaneControlTypeId, L"TrayNotifyWnd");
        return rows.result(out);
    }

    bool read(HWND bar, const RECT& bounds, Sample& out) {
        return inspect(bar, bounds, out, nullptr);
    }
};
} // namespace ls
