#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/observe.h"
#include <atomic>
#include <cassert>

#pragma comment(lib, "gdi32.lib")

// This HWND stays beyond the virtual screen. Keep the message loop separate from the
// UIA worker so the test exercises the real COM cache and child traversal.
static DWORD WINAPI makeFixture(void* ready) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"LsTestParent";
    assert(RegisterClassW(&wc));
    HWND bar = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, nullptr, WS_POPUP,
        GetSystemMetrics(SM_XVIRTUALSCREEN) - 200, 0, 60, 800, nullptr, nullptr, nullptr, nullptr);
    assert(bar);
    for (int y : {0, 50, 100, 700, 750}) {
        HWND child = CreateWindowExW(0, L"Button", L"", WS_CHILD | WS_VISIBLE,
            0, y, 60, 50, bar, nullptr, nullptr, nullptr);
        assert(child);
    }
    ShowWindow(bar, SW_SHOWNOACTIVATE);
    *static_cast<std::atomic<HWND>*>(ready) = bar;
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_APP && !msg.hwnd) {
            HRGN clip = CreateRectRgn(0, 0, 60, 150);
            HRGN bottom = CreateRectRgn(0, 700, 60, 800);
            CombineRgn(clip, clip, bottom, RGN_OR);
            DeleteObject(bottom);
            assert(SetWindowRgn(bar, clip, FALSE));
            HWND child = CreateWindowExW(0, L"Button", L"", WS_CHILD | WS_VISIBLE,
                0, 150, 60, 50, bar, nullptr, nullptr, nullptr);
            assert(child);
            SetEvent(reinterpret_cast<HANDLE>(msg.wParam));
        } else DispatchMessageW(&msg);
    }
    DestroyWindow(bar);
    return 0;
}

static void fixtureTest() {
    assert(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
    std::atomic<HWND> fixture{nullptr};
    DWORD thread = 0;
    HANDLE worker = CreateThread(nullptr, 0, makeFixture, &fixture, 0, &thread);
    assert(worker);
    for (int i = 0; !fixture && i < 200; ++i) Sleep(10);
    assert(fixture);
    {
        RECT rect;
        assert(GetWindowRect(fixture, &rect));
        ls::Observer observer;
        ls::Sample s;
        bool read = observer.inspect(fixture, rect, s, stderr);
        std::fprintf(stderr, "fixture: %d %d %d\n", read, s.appsEnd, s.trayStart);
        assert(read && s.appsEnd == 150 && s.trayStart == 700);
        HANDLE changed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        assert(changed);
        assert(PostThreadMessageW(thread, WM_APP, reinterpret_cast<WPARAM>(changed), 0));
        assert(WaitForSingleObject(changed, 3000) == WAIT_OBJECT_0);
        CloseHandle(changed);
        assert(observer.read(fixture, rect, s));
        assert(s.appsEnd == 200 && s.trayStart == 700);
    }
    PostThreadMessageW(thread, WM_QUIT, 0, 0);
    WaitForSingleObject(worker, 3000);
    CloseHandle(worker);
    CoUninitialize();
}

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    using ls::observation::Rows;
    const RECT screen{-1920, -100, -1860, 980};
    ls::Sample s;
    Rows rows(screen);
    rows.add(screen, UIA_PaneControlTypeId, L"Taskbar.TaskbarFrame");
    rows.add({-1920, -94, -1860, -48}, UIA_ButtonControlTypeId, L"ExperienceToggleButton");
    rows.add({-1920, -46, -1860, -2}, UIA_ButtonControlTypeId, L"Taskbar.TaskListButton");
    assert(!rows.result(s)); // No tray yet
    rows.add({-1918, 916, -1862, 977}, UIA_ButtonControlTypeId, L"SystemTray.OmniButton");
    rows.add({-1919, 760, -1865, 950}, UIA_PaneControlTypeId, L"TrayNotifyWnd");
    rows.add({-1915, 16, -1865, 71}, UIA_ButtonControlTypeId, L"");
    rows.add({-1908, 29, -1872, 59}, UIA_ImageControlTypeId, L"IconView");
    assert(rows.result(s) && s.appsEnd == 171 && s.trayStart == 860);
    rows.add({-1920, 66, -1860, 746}, UIA_ButtonControlTypeId, L"TaskListButton");
    assert(!rows.result(s) && s.appsEnd == 0 && s.trayStart == 0 && s.packed);

    Rows generic({0, 0, 60, 1080});
    generic.add({0, 1020, 60, 1080}, UIA_ButtonControlTypeId, L"Button");
    generic.add({0, 400, 60, 460}, UIA_ButtonControlTypeId, L"Button");
    assert(!generic.result(s)); // Centered
    generic.add({0, 0, 60, 60}, UIA_ButtonControlTypeId, L"Button");
    assert(generic.result(s) && s.appsEnd == 460 && s.trayStart == 1020);
    generic.add({0, 460, 60, 1018}, UIA_ButtonControlTypeId, L"Button");
    assert(!generic.result(s));
    fixtureTest();
    std::puts("Observation tests passed");
}
