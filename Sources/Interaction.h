#ifndef DESKTOP_PET_INTERACTION_H
#define DESKTOP_PET_INTERACTION_H

#include "Toy.h"

// Both clients use top-left coordinates, measured in logical points.
enum { PetSize = 200, TileSize = 160, TilesPerRow = 8 };

static inline int petHitsBand(double x, double y) {
    double dx = x - BandX, dy = y - BandY;
    return dx * dx + dy * dy <= 18 * 18;
}

// Horizontal flicks choose a side. When aiming upward, split the two rays
// from the band to the eyes so dragging directly onto either eye also works.
static inline int petEye(double dx, double dy) {
    if (hypot(dx, dy) < 8) return -1;
    return dx > 0.69 * fmax(0, -dy);
}

enum { ReleaseMs = 750 };
static inline int petStretch(double ms) {
    return 1 + (int)(17 * petClamp(ms / HoldMs, 0, 1));
}

// Tile 0 is the resting band. Playback uses elapsed time so delayed callbacks
// can skip a frame without changing the duration of the reaction.
static inline int petFrame(int elapsedMs, int right) {
    if (elapsedMs < 0 || elapsedMs >= 3000) return 0;
    int frame = elapsedMs * 24 / 1000;
    if (frame < 18) return 1 + frame;                      // hook and stretch
    if (frame < 34) return 19 + right * 16 + frame - 18; // flight, impact, return

    // Poses 0..5 go from almost open to fully shut. Keep the eye narrowed
    // between the short blinks, then relax it back to the resting pose.
    static const unsigned char lids[] = {
        5, 4, 3, 3, 4, 5, 5, 4, 3, 2, 3, 5, 5, 4, 3, 3,
        4, 5, 5, 4, 3, 2, 2, 3, 5, 5, 4, 3, 2, 2, 1, 0
    };
    int i = frame - 34;
    if (i >= (int)sizeof(lids)) return 0;
    return 51 + right * 6 + lids[i];
}
#endif
