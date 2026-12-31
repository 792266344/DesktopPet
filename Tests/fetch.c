#undef NDEBUG
#include "../Sources/Interaction.h"
#include <assert.h>
#include <stdio.h>

static void checkThrow(double dx, double dy, double left, double top, double width, double height) {
    Fetch g = petAim(dx, dy, left, top, left + width, top + height);
    assert(g.aimed);
    assert(g.target.x >= left + 15 && g.target.x <= left + width - 15);
    assert(g.target.y >= top + 15 && g.target.y <= top + height - 15);
    assert(fabs((g.target.x - PlugX) * dy - (g.target.y - PlugY) * dx) < 1e-6);
    PetPoint mid = petArc(g, 0.5);
    assert(fabs(mid.x - (PlugX + g.target.x) / 2) < 1e-6);
    assert(mid.y < (PlugY + g.target.y) / 2);
    double dt = g.flight / 2000.0;
    assert(fabs((PlugY + g.target.y - 2 * mid.y) / (dt * dt) - Gravity) < 1e-6);
    for (int i = 0; i <= 100; i++) {
        PetPoint p = petFetch(g, g.flight * i / 100).plug;
        PetPoint predicted = petArc(g, i / 100.0);
        assert(hypot(p.x - predicted.x, p.y - predicted.y) < 1e-6);
        assert(p.y >= top + 14 - 1e-6 && p.y <= top + height - 14);
        assert(p.x >= left + 14 && p.x <= left + width - 14);
    }
    int caught = 0, carrying = 0, arrived = 0;
    for (int t = 0; t < 8000; t += 7) {
        FetchFrame f = petFetch(g, t);
        assert(f.pose >= -1 && f.pose < 16);
        assert(f.cat.x >= left && f.cat.y >= top);
        assert(f.cat.x <= left + width - 200 && f.cat.y <= top + height - 200);
        if (t > g.flight && t < 160 + g.chase) {
            assert(f.plug.x == g.target.x && f.plug.y == g.target.y);
            arrived++;
        }
        if (t > 160 + g.chase + 220 && t < 160 + g.chase + 600 + g.back) {
            PetPoint p = petMouth(f);
            assert(fabs(f.plug.x - p.x) < 1e-6 && fabs(f.plug.y - p.y) < 1e-6);
            if (f.pose == 15) caught++;
            if (f.pose >= 0 && f.pose < 8) carrying++;
        }
        if (f.done) {
            assert(f.cat.x == 0 && f.cat.y == 0 && f.pose == -1);
            assert(f.plug.x == PlugX && f.plug.y == PlugY);
            assert(caught && carrying && arrived);
            return;
        }
    }
    assert(0 && "did not return");
}

int main(void) {
    assert(petHitsPlug(PlugX, PlugY) && !petHitsPlug(BandX, BandY));
    assert(petHitsBand(BandX, BandY) && !petHitsBand(PlugX, PlugY));
    assert(petEye(1, -3) == -1 && petEye(-16, 0) == 0 && petEye(16, 0) == 1);
    assert(petEye(64 - BandX, 90 - BandY) == 0 && petEye(115 - BandX, 85 - BandY) == 1);
    assert(petStretch(0) == 1 && petStretch(HoldMs) == 18 && petStretch(2000) == 18);
    assert(petFrame(ReleaseMs, 0) == 19 && petFrame(ReleaseMs, 1) == 35);
    assert(petFrame(ReleaseMs + 2000, 1) == 0);
    assert(!petAim(3,-4,0,0,1280,720).aimed);
    assert(!petHold(349).hand && petHold(350).hand);
    for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) {
        if (!x && !y) continue;
        checkThrow(5000*x, 5000*y, -1210, -610, 1440, 900);
        checkThrow(35*x, 23*y, -715, -413, 1920, 1080);
        checkThrow(4000*x, 2130*y, 0, 0, 3840, 2160);
    }
    puts("Band selection, release and 24 ballistic fetch paths passed");
}
