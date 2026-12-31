#ifndef DESKTOP_PET_TOY_H
#define DESKTOP_PET_TOY_H

#include "Fetch.h"
#include <string.h>
#include <stdlib.h>

// A small, transparent 200-point canvas. Both native clients supply top-down
// premultiplied BGRA pixels. No screen-sized surface or desktop capture needed.
enum { ToySize = 512 };
typedef struct {
    unsigned char *bits;
    int side;
    const unsigned char *art;
} ToyCanvas;

static inline void toyOver(unsigned char *out, const unsigned char *in) {
    int remaining = 255 - in[3];
    for (int c = 0; c < 4; c++)
        out[c] = in[c] + (out[c] * remaining + 127) / 255;
}

// Inverse map a small square around each sprite into the 2x2 prop sheet.
static inline void toySprite(ToyCanvas dst, int tile, double x, double y, double angle) {
    double scale = dst.side / 200.0, radius = tile >= 2 ? 39 : 19;
    double a = cos(angle) * 2.56, b = sin(angle) * 2.56;
    int firstX = (int)fmax(0, (x - radius) * scale);
    int firstY = (int)fmax(0, (y - radius) * scale);
    for (int j = firstY; j < dst.side && j < (y + radius) * scale; j++) {
        double dy = (j + 0.5) / scale - y;
        for (int i = firstX; i < dst.side && i < (x + radius) * scale; i++) {
            double dx = (i + 0.5) / scale - x;
            double u = 127.5 + a * dx + b * dy;
            double v = 127.5 - b * dx + a * dy;
            if (u < 0 || v < 0 || u >= 255 || v >= 255) continue;
            int ix = (int)u, iy = (int)v;
            const unsigned char *src = dst.art + 4 * (ix + (tile % 2) * 256 +
                                        (iy + (tile / 2) * 256) * ToySize);
            double fx = u - ix, fy = v - iy;
            unsigned char sample[4];
            for (int c = 0; c < 4; c++) {
                double p = src[c] * (1 - fx) + src[c+4] * fx;
                double q = src[c+4*ToySize] * (1 - fx) + src[c+4*ToySize+4] * fx;
                sample[c] = (unsigned char)(p * (1 - fy) + q * fy + 0.5);
            }
            if (sample[3]) toyOver(dst.bits + 4 * (j * dst.side + i), sample);
        }
    }
}

// Mint highlights are outlined in dark teal to stay readable on light desktops.
static inline void toyRing(ToyCanvas dst, double x, double y, double radius,
                           double width, int pink) {
    double scale = dst.side / 200.0, extent = radius + width + 2;
    int firstX = (int)fmax(0, (x - extent) * scale);
    int firstY = (int)fmax(0, (y - extent) * scale);
    for (int j = firstY; j < dst.side && j < (y + extent) * scale; j++) {
        double dy = (j + 0.5) / scale - y;
        for (int i = firstX; i < dst.side && i < (x + extent) * scale; i++) {
            double dx = (i + 0.5) / scale - x;
            double d = fabs(sqrt(dx*dx + dy*dy) - radius) - width;
            if (d > 2) continue;
            double fade = petClamp((1 - d) * scale + 0.5, 0, 1);
            double light = petClamp(0.5 - d * scale, 0, 1);
            unsigned char pixel[] = {(unsigned char)((66 + 104 * light) * fade),
                                     (unsigned char)((61 + 194 * light) * fade),
                                     (unsigned char)((10 + 113 * light) * fade),
                                     (unsigned char)(255 * fade)};
            if (pink) {
                pixel[0] = (unsigned char)((47 + 114 * light) * fade);
                pixel[1] = (unsigned char)((14 + 105 * light) * fade);
                pixel[2] = (unsigned char)((100 + 155 * light) * fade);
            }
            toyOver(dst.bits + 4 * (j * dst.side + i), pixel);
        }
    }
}

static inline void toyShadow(ToyCanvas dst, double x, double y,
                             double rx, double ry, double strength) {
    double scale = dst.side / 200.0;
    for (int j = (int)fmax(0, (y - ry) * scale); j < dst.side && j < (y + ry) * scale; j++) {
        double dy = ((j + 0.5) / scale - y) / ry;
        for (int i = (int)fmax(0, (x - rx) * scale); i < dst.side && i < (x + rx) * scale; i++) {
            double dx = ((i + 0.5) / scale - x) / rx;
            double a = strength * fmax(0, 1 - dx*dx - dy*dy);
            unsigned char pixel[] = {(unsigned char)(22*a), (unsigned char)(32*a),
                                     (unsigned char)(58*a), (unsigned char)(255*a)};
            toyOver(dst.bits + 4 * (j * dst.side + i), pixel);
        }
    }
}

static inline void toyFloor(ToyCanvas dst, int cat, int band, int plug) {
    if (cat) toyShadow(dst, 92, 187, 67, 11, 0.63);
    if (band) toyShadow(dst, BandX, BandY + 3, 17, 6, 0.48);
    if (plug) toyShadow(dst, PlugX, PlugY + 6, 16, 4, 0.60);
}

static inline void toyBandGuide(ToyCanvas dst, int eye) {
    if (eye < 0) return;
    double x = eye ? 115 : 64, y = eye ? 85 : 90;
    for (int i = 1; i <= (eye ? 5 : 3); i++) {
        double t = i / 8.0;
        toyRing(dst, 36 + (x - 36)*t, 132 + (y - 132)*t - 20*t*(1-t), 0, 1.8, 1);
    }
    // Bracket the selected eye without obscuring the iris.
    for (int s = -1; s <= 1; s += 2)
        for (int i = -2; i <= 2; i++)
            toyRing(dst, x + 4*i, y + s*(21 - abs(i)), 0, 1.6, 1);
}

// Layer 1 follows the plug. Layer 2 marks the target, then shows the flick.
static inline void toyOverlay(ToyCanvas dst, Fetch g, FetchFrame f, int layer) {
    memset(dst.bits, 0, (size_t)dst.side * dst.side * 4);
    double x = cos(g.angle), y = sin(g.angle);
    if (layer == 2 && f.aiming) {
        toyRing(dst, 100, 100, 12, 1.5, 0);
        toyRing(dst, 100, 100, 0, 3, 0);
        return;
    }
    if ((layer == 1 && f.hand == 1) || (layer == 2 && f.hand == 2)) {
        toySprite(dst, 1 + f.hand, 100 - 31*x, 100 - 31*y, g.angle);
    }
    if (layer != 1) return;
    double speed = hypot(g.target.x - PlugX, g.target.y - PlugY - g.bend);
    if (f.aiming && !f.hand) {
        for (int i = 0; i < 3; i++)
            if (f.charge > i / 3.0) toyRing(dst, 94 + i*6, 85, 0, 1.5, 0);
    } else if (f.aiming && g.aimed && speed > 0) {
        for (int i = 0; i < 6; i++) {
            double t = (22 + 13*i) / speed;
            if (t >= 0.85) break;
            PetPoint p = petArc(g, t);
            toyRing(dst, 100 + p.x - PlugX, 100 + p.y - PlugY, 0, 2.6 - i*0.25, 0);
        }
    }
    if (f.trail > 0) {
        double v = hypot(g.target.x - PlugX, g.target.y - PlugY + g.bend*(2*f.progress - 1));
        for (int i = 0; i < 3; i++) {
            double t = f.progress - (18 + 9*i) / fmax(1, v);
            if (t < 0) break;
            PetPoint p = petArc(g, t);
            toyRing(dst, 100 + p.x - f.plug.x, 100 + p.y - f.plug.y, 0, (3-i)*f.trail, 0);
        }
    }
    toySprite(dst, 1, 100, 100, f.tilt);
}
#endif
