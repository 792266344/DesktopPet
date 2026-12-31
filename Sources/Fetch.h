#ifndef DESKTOP_PET_FETCH_H
#define DESKTOP_PET_FETCH_H

#include <math.h>

// Distances in logical points, down and right from the pet's original top left.
// Both platforms keep that origin fixed throughout a throw, including on monitors
// with negative desktop coordinates.
enum { PlugX = 176, PlugY = 181, BandX = 23, BandY = 183, HoldMs = 350, RunGrid = 4 };
static const double PlugTilt = -0.17;
static const double Gravity = 3200.0; // points per second squared
typedef struct { double x, y; } PetPoint;
typedef struct {
    PetPoint target, stop;
    double angle, flight, chase, back, bend;
    int left, aimed;
} Fetch;
typedef struct {
    PetPoint cat, plug;
    int pose, flip, hand, aiming, done;
    double tilt, charge, trail, progress;
} FetchFrame;

static inline double petClamp(double n, double lo, double hi) {
    return n < lo ? lo : n > hi ? hi : n;
}

static inline double petEase(double t) {
    t = petClamp(t, 0, 1);
    return t * t * (3 - 2 * t);
}

static inline PetPoint petMix(PetPoint a, PetPoint b, double t) {
    return (PetPoint){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

static inline int petHitsPlug(double x, double y) {
    return hypot(x - PlugX, y - PlugY) <= 18;
}

static inline Fetch petAim(double dx, double dy, double left, double top,
                           double right, double bottom) {
    Fetch g = {0};
    g.aimed = hypot(dx, dy) >= 8;
    // Clip the ray, not its endpoints independently, to preserve direction.
    double gain = 2.5;
    if (dx > 0) gain = fmin(gain, (right - 15 - PlugX) / dx);
    if (dx < 0) gain = fmin(gain, (left + 15 - PlugX) / dx);
    if (dy > 0) gain = fmin(gain, (bottom - 15 - PlugY) / dy);
    if (dy < 0) gain = fmin(gain, (top + 15 - PlugY) / dy);
    gain = fmax(0, gain);
    g.target = (PetPoint){petClamp(PlugX + dx * gain, left + 15, right - 15),
                          petClamp(PlugY + dy * gain, top + 15, bottom - 15)};
    g.left = g.target.x < 100;
    g.stop = (PetPoint){petClamp(g.target.x - (g.left ? 66 : 134), left, right - 200),
                        petClamp(g.target.y - 165, top, bottom - 200)};
    double distance = hypot(g.stop.x, g.stop.y);
    // Solve time up + time down at constant gravity. The ceiling limits the
    // apex, never the individual samples, so the flight doesn't flatten out.
    double vx = g.target.x - PlugX, vy = g.target.y - PlugY;
    double rise = fmin(275, 26 + 0.16 * hypot(vx, vy));
    double apex = fmax(top + 14, fmin(PlugY, g.target.y) - rise);
    double up = sqrt(2 * fmax(0, PlugY - apex) / Gravity);
    double down = sqrt(2 * fmax(0, g.target.y - apex) / Gravity);
    g.flight = 1000 * (up + down);
    g.bend = 0.5 * Gravity * (up + down) * (up + down);
    g.angle = g.aimed ? atan2(vy - g.bend, vx) : -2.36;
    g.chase = petClamp(350 + distance * 0.74, g.flight + 30, 2650);
    g.back = petClamp(380 + distance * 0.92, 430, 3150);
    return g;
}

// Linear horizontal motion and y(t) = y0 + v0*t + gravity*t*t/2.
// t is a fraction of the total flight time. The guide samples this same path.
static inline PetPoint petArc(Fetch g, double t) {
    PetPoint p = petMix((PetPoint){PlugX, PlugY}, g.target, t);
    p.y -= g.bend * t * (1 - t);
    return p;
}

static inline FetchFrame petHold(double ms) {
    FetchFrame f = {0};
    f.pose = -1;
    f.plug = (PetPoint){PlugX, PlugY};
    f.tilt = PlugTilt;
    f.aiming = 1;
    f.charge = petClamp(ms / HoldMs, 0, 1);
    f.hand = f.charge >= 1;
    return f;
}

// The projected smile in each of Art/fetch.py's sixteen 3D poses.
static inline PetPoint petMouth(FetchFrame f) {
    static const PetPoint anchors[] = {
        {141,112.9}, {141.2,114.5}, {141.7,118.2}, {142.2,121.9},
        {142.4,123.5}, {142.2,121.9}, {141.7,118.2}, {141.2,114.5},
        {101,102.8}, {115.5,108.2}, {129.1,113.4}, {141.7,118.2},
        {140.2,128.9}, {138.4,139.4}, {136.2,149.7}, {133.8,159.8}
    };
    PetPoint p = f.pose < 0 ? (PetPoint){91,103} : anchors[f.pose];
    return (PetPoint){f.cat.x + (f.flip ? 200 - p.x : p.x), f.cat.y + p.y + 5};
}

static inline int petStride(double ms, double duration) {
    int cycles = (int)round(duration / 310);
    return (int)(ms / duration * cycles * 8 + 2) % 8;
}

static inline FetchFrame petFetch(Fetch g, double ms) {
    FetchFrame f = {0};
    PetPoint dock = {PlugX, PlugY}, home = {0, 0};
    f.pose = -1;
    f.flip = g.left;
    f.plug = g.target;
    f.tilt = PlugTilt;
    f.hand = ms < 135 ? 2 : 0;
    if (ms < g.flight) {
        double t = ms / g.flight;
        f.progress = t;
        f.plug = petArc(g, t);
        f.tilt += 12.566370614 * t;
        f.trail = 1 - t;
    }
    double t = ms - 160;
    if (t < 0) {
        if (ms >= 60) f.pose = 8 + (int)((ms - 60) / 25);
        return f;
    }
    if (t < g.chase) {
        f.cat = petMix(home, g.stop, petEase(t / g.chase));
        f.pose = petStride(t, g.chase);
        return f;
    }
    t -= g.chase;
    f.cat = g.stop;
    if (t < 280) {
        f.pose = 11 + (int)petClamp(t / 34, 0, 4);
        // At the edges the cat stays visible and scoops the toy inwards.
        double scoop = petEase((t - 45) / 170);
        f.plug = petMix(g.target, petMouth(f), scoop);
        f.tilt *= 1 - scoop;
        return f;
    }
    t -= 280;
    f.tilt = 0;
    if (t < 224) {
        f.pose = 15 - (int)(t / 28);
    } else if (t < 320) {
        f.flip = !g.left;
        f.pose = 9 + (int)((t - 224) / 32);
    } else if (t < 320 + g.back) {
        t -= 320;
        f.flip = !g.left;
        f.cat = petMix(g.stop, home, petEase(t / g.back));
        f.pose = petStride(t, g.back);
        f.tilt = 0.13 * sin(t * 0.02);
    } else {
        t -= 320 + g.back;
        f.cat = home;
        if (t < 128) {
            f.flip = !g.left;
            f.pose = 11 - (int)(t / 32);
        } else {
            f.flip = 0;
            double drop = petEase((t - 128) / 370);
            f.plug = petMix(petMouth(f), dock, drop);
            f.plug.y -= 24 * sin(3.141592654 * drop);
            f.tilt = PlugTilt * drop;
            f.done = t >= 498;
            if (f.done) f.plug = dock;
            return f;
        }
    }
    f.plug = petMouth(f);
    return f;
}
#endif
