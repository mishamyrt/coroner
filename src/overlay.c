#include "overlay.h"
#include "skylight.h"

#include <stdio.h>
#include <stdlib.h>

// Two 32-bit groups of SkyLight window tags.
static const uint64_t ignoreEvents = 1ULL << 9, allSpaces = 1ULL << 11,
                      preventActivation = 1ULL << 16, ignoreCycle = 1ULL << 18,
                      ignoreExpose = 1ULL << 39, superSticky = 1ULL << 45;

static CGError create(int cid, Overlay *o) {
    CGRect local = {CGPointZero, o->frame.size};
    CFTypeRef shape = NULL;
    CGError status = CGSNewRegionWithRect(&local, &shape);
    if (status) return status;
    CFTypeRef empty = CGRegionCreateEmptyRegion();
    uint64_t tags = ignoreEvents | allSpaces | preventActivation | ignoreCycle | ignoreExpose | superSticky;
    // Buffered backing, transparent shape. Finish painting before ordering in.
    status = SLSNewWindowWithOpaqueShapeAndContext(cid, 2, shape, empty, 13 | (1 << 18), &tags,
                                                   o->frame.origin.x, o->frame.origin.y, 64, &o->id, NULL);
    CFRelease(shape);
    CFRelease(empty);
    if (status) return status;
    if ((status = SLSSetMouseEventEnableFlags(cid, o->id, false)) ||
        (status = SLSSetWindowOpacity(cid, o->id, false)) ||
        (status = SLSSetWindowResolution(cid, o->id, o->scale)) ||
        (status = SLSSetWindowLevel(cid, o->id, kCGScreenSaverWindowLevel))) return status;

    int zero = 0;
    CFNumberRef density = CFNumberCreate(NULL, kCFNumberIntType, &zero);
    const void *keys[] = {CFSTR("com.apple.WindowShadowDensity")};
    const void *values[] = {density};
    CFDictionaryRef shadow = CFDictionaryCreate(NULL, keys, values, 1, NULL, NULL);
    SLSWindowSetShadowProperties(o->id, shadow);
    CFRelease(shadow);
    CFRelease(density);

    CGContextRef ctx = SLWindowContextCreate(cid, o->id, NULL);
    if (!ctx) return kCGErrorFailure;
    CGFloat radius = local.size.width;
    CGRect clip = CGContextGetClipBoundingBox(ctx);
    CGContextScaleCTM(ctx, clip.size.width / radius, clip.size.height / radius);
    drawCorner(ctx, o->corner, radius, o->continuous);
    CGContextFlush(ctx);
    status = SLSFlushWindowContentRegion(cid, o->id, NULL);
    CGContextRelease(ctx);
    if (status) return status;
    return SLSOrderWindow(cid, o->id, 1, 0);
}

static bool matches(const Overlay *a, const Overlay *b) {
    return a->display == b->display && a->corner == b->corner &&
           a->continuous == b->continuous && a->scale == b->scale &&
           CGRectEqualToRect(a->frame, b->frame);
}

static bool contains(const Overlay *list, size_t count, CGWindowID id) {
    for (size_t i = 0; i < count; i++) if (list[i].id == id) return true;
    return false;
}

// Takes ownership of next. If creation fails, keep every previous window.
bool replaceOverlays(int cid, Overlay *next, size_t count) {
    static Overlay *current;
    static size_t length;
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < length; j++) {
            if (matches(&next[i], &current[j])) {
                next[i].id = current[j].id;
                break;
            }
        }
        if (next[i].id) continue;
        CGError status = create(cid, &next[i]);
        if (status) {
            fprintf(stderr, "Cannot create overlay on display %u (SkyLight error %d)\n",
                    next[i].display, status);
            for (size_t j = 0; j <= i; j++)
                if (next[j].id && !contains(current, length, next[j].id))
                    SLSReleaseWindow(cid, next[j].id);
            free(next);
            return false;
        }
    }
    for (size_t i = 0; i < length; i++)
        if (!contains(next, count, current[i].id)) SLSReleaseWindow(cid, current[i].id);
    free(current);
    current = next;
    length = count;
    return true;
}
