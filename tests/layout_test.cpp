#include "../src/layout.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace ls;
    assert(!Layout::measure(48,1440,0,1200,96).valid());
    assert(!Layout::measure(48,1440,1210,1220,96).valid());
    assert(!Layout::measure(48,1440,400,1440,96).valid());
    Layout full{48,1440};
    auto complete=full.region(false);
    assert(!full.split() && PtInRegion(complete,47,720));
    DeleteObject(complete);
    for (int n=1;n<=3;n++) {
        int w=48*n, h=1440*n;
        auto l=Layout::measure(w,h,275*n,1220*n,96*n);
        assert(l.valid() && l.upper==282*n && l.lower==1213*n);
        auto r=l.region(false);
        assert(r && PtInRegion(r,0,0) && PtInRegion(r,w-1,h-1));
        assert(!PtInRegion(r,-1,0) && !PtInRegion(r,w,h-1));
        for (int x=0;x<w;x++) {
            assert(PtInRegion(r,x,275*n-1) && PtInRegion(r,x,1220*n));
            assert(!PtInRegion(r,x,h/2));
        }
        assert(!PtInRegion(r,w-1,l.upper-1));
        DeleteObject(r);
        r=l.region(true);
        RECT rc;
        assert(GetRgnBox(r,&rc)==NULLREGION);
        DeleteObject(r);
    }
    RECT bar{0,0,48,1440};
    Hover v;
    v.show(0);
    assert(!v.tick(bar,{60,0},false,640));
    assert(v.tick(bar,{60,0},false,660) && v.hidden);
    assert(!v.tick(bar,{-1,400},false,710));
    assert(!v.tick(bar,{10,500},false,740));
    assert(v.tick(bar,{0,500},false,800) && !v.hidden);
    assert(!v.tick(bar,{45,22},false,2000));
    assert(v.tick(bar,{500,0},false,3000));
    assert(v.tick(bar,{500,0},true,3100) && !v.hidden);
    std::puts("Layout and edge reveal tests passed");
}
