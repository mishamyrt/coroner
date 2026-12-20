#pragma once

#include "corner.h"

typedef struct {
    CGWindowID id;
    CGDirectDisplayID display;
    Corner corner;
    CGRect frame;
    double scale;
    bool continuous;
} Overlay;

bool replaceOverlays(int connection, Overlay *next, size_t count);
