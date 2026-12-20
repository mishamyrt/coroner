#include "overlay.h"
#include "skylight.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

// Read back only this test process's own masks. No capture API is used in Coroner.
extern CFArrayRef SLSHWCaptureWindowList(int, CGWindowID *, int, uint32_t);
extern CGError SLSGetWindowTags(int, CGWindowID, uint64_t *, size_t);

static void checkWindow(int cid, CGWindowID id, Corner corner) {
    uint64_t tags = 0;
    assert(SLSGetWindowTags(cid, id, &tags, 64) == kCGErrorSuccess);
    assert(tags & (1ULL << 9)); // Ignore mouse events.
    assert(tags & (1ULL << 11)); // All Spaces.
    CFArrayRef images = SLSHWCaptureWindowList(cid, &id, 1, (1 << 8) | (1 << 11));
    assert(images && CFArrayGetCount(images) == 1);
    CGImageRef image = (CGImageRef)CFArrayGetValueAtIndex(images, 0);
    uint8_t alpha[64][64] = {0};
    CGContextRef ctx = CGBitmapContextCreate(alpha, 64, 64, 8, 64, NULL, (CGBitmapInfo)kCGImageAlphaOnly);
    assert(ctx);
    CGContextDrawImage(ctx, CGRectMake(0, 0, 64, 64), image);
    int x = (corner == TopLeft || corner == BottomLeft) ? 0 : 63;
    int y = (corner == TopLeft || corner == TopRight) ? 0 : 63;
    assert(alpha[y][x] == 255);
    // At the tangents the outermost pixel may be partially covered.
    assert(alpha[63-y][x] < 16 && alpha[y][63-x] < 16);
    assert(!alpha[63-y][63-x] && !alpha[32][32]);
    CGContextRelease(ctx);
    CFRelease(images);
}

int main(void) {
    int cid = SLSMainConnectionID();
    CGDirectDisplayID display = CGMainDisplayID();
    CGRect screen = CGDisplayBounds(display);
    CGWindowID previous[CornerCount] = {0};
    for (int pass = 0; pass < 2; pass++) {
        Overlay *windows = calloc(CornerCount, sizeof(*windows));
        for (Corner c = 0; c < CornerCount; c++) {
            windows[c] = (Overlay){.display = display, .corner = c, .scale = 2,
                                   .frame = cornerFrame(screen, c, 16, 32),
                                   .continuous = !pass || c != TopRight};
            assert(windows[c].frame.size.width == 32);
        }
        assert(replaceOverlays(cid, windows, CornerCount));
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.4, false);
        for (Corner c = 0; c < CornerCount; c++) {
            CGWindowID id = windows[c].id;
            if (pass) assert((id != previous[c]) == (c == TopRight));
            checkWindow(cid, id, c);
            previous[c] = id;
        }
    }
    assert(replaceOverlays(cid, NULL, 0));
    puts("SkyLight mask pixels, tags and window reuse passed");
}
