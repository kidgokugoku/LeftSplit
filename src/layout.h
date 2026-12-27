#pragma once
#include <windows.h>
#include <algorithm>

#pragma comment(lib,"gdi32.lib")
namespace ls {
struct Layout {
    int w = 0, h = 0, upper = 0, lower = 0, radius = 0;
    static Layout measure(int w, int h, int end, int start, UINT dpi) {
        int pad = MulDiv(7, dpi, 96);
        if (w < 16 || h < w * 3 || end < 1 || start >= h ||
            start - end < pad * 2 + MulDiv(12, dpi, 96)) return {};
        return {w, h, end + pad, start - pad, (std::min)(w/3, pad)};
    }
    bool valid() const { return w > 0; }
    bool split() const { return valid() && lower > upper; }
    // Only round the corners facing the gap. The outside corners must
    // remain clickable all the way to the physical edge of the display.
    HRGN region(bool hidden) const {
        if (!valid()) return nullptr;
        if (hidden) return CreateRectRgn(0,0,0,0);
        if (!split()) return CreateRectRgn(0,0,w,h);
        int d = 2*radius;
        HRGN a = CreateRoundRectRgn(-radius, -radius, w+1, upper+1, d, d);
        HRGN b = CreateRoundRectRgn(-radius, lower, w+1, h+radius+1, d, d);
        HRGN frame = CreateRectRgn(0,0,w,h);
        bool ok = a && b && frame && CombineRgn(a,a,b,RGN_OR) != ERROR &&
                  CombineRgn(a,a,frame,RGN_AND) != ERROR;
        if (frame) DeleteObject(frame);
        if (b) DeleteObject(b);
        if (ok) return a;
        if (a) DeleteObject(a);
        return nullptr;
    }
};

struct Hover {
    bool hidden = false;
    ULONGLONG until = 0;
    void show(ULONGLONG now) { hidden = false; until = now + 650; }
    bool tick(RECT bounds, POINT p, bool focused, ULONGLONG now) {
        bool before = hidden;
        bool atEdge = p.y >= bounds.top && p.y < bounds.bottom && p.x >= bounds.left &&
                    p.x < (hidden ? bounds.left + 2 : bounds.right + 3);
        if (atEdge || focused) show(now);
        else if (now >= until) hidden = true;
        return before != hidden;
    }
};
} // namespace ls
