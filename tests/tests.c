#include "corner.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void testConfig(void) {
    char error[512];
    const char *uuid = "8e2df293-8f90-4cb0-806d-7f36496da3b1";
    Config *cfg = parseConfig("{}", error, sizeof error);
    assert(cfg && !hasFullscreenStyle(cfg) && !hasDisplayProfiles(cfg));
    CornerStyle style = displayStyle(cfg, true, uuid, false);
    assert(style.radius[BottomRight] == 16 && style.continuous && style.topInset == 0);
    freeConfig(cfg);

    cfg = parseConfig(
        "{\"radius\":20,\"topLeft\":0,"
        "\"external\":{\"curve\":\"circular\",\"topInset\":\"menuBar\"},"
        "\"builtIn\":{\"radius\":13},"
        "\"displays\":{\"8E2DF293-8F90-4CB0-806D-7F36496DA3B1\":"
        "{\"bottomLeft\":6,\"fullscreen\":{\"topLeft\":4}}},"
        "\"fullscreen\":{\"radius\":9,\"topInset\":\"safeArea\"}}", error, sizeof error);
    assert(cfg && hasFullscreenStyle(cfg) && hasDisplayProfiles(cfg));
    style = displayStyle(cfg, false, uuid, false);
    assert(style.radius[TopLeft] == 0 && style.radius[BottomLeft] == 6);
    assert(style.radius[TopRight] == 20 && !style.continuous && style.topInset == MenuBarInset);
    style = displayStyle(cfg, true, "", false);
    assert(style.radius[TopLeft] == 13 && style.radius[BottomLeft] == 13);
    style = displayStyle(cfg, false, uuid, true);
    assert(style.radius[TopLeft] == 4 && style.radius[BottomLeft] == 9 && style.topInset == SafeAreaInset);
    freeConfig(cfg);

    cfg = parseConfig("{\"topLeft\": 0, \"radius\": 2.56e2, \"topInset\": 32, \"curv\\u0065\": \"continuous\"}", error, sizeof error);
    assert(cfg);
    style = displayStyle(cfg, true, "", false);
    assert(style.radius[TopLeft] == 0 && style.radius[TopRight] == 256 && style.topInset == 32);
    freeConfig(cfg);

    const char *invalid[] = {
        "", "{}{}",
        "[]", "true", "{", "{\"radius\":true}", "{\"bottomRight\":-1}", "{\"curve\":1}",
        "{\"radius\":257}", "{\"radius\":1.5}", "{\"radius\":01}", "{\"radius\":+5}",
        "{\"radius\":0.}", "{\"radius\":1e}", "{\"radius\":1,}", "{\"radius\":1,\"radius\":2}",
        "{\"radius\":1 \"topLeft\":2}", "{\"topInset\":\"invalid\"}", "{\"radius\":\"16\"}",
        "{\"external\":{\"builtIn\":{}}}", "{\"external\":{\"fullscreen\":[]}}",
        "{\"displays\":{\"bad\":{}}}", "{\"fullscreen\":{\"fullscreen\":{}}}",
        "{\"builtIn\":null}", "{\"radius\\u0000\":5}", "{\"\\u0", "{\"curvature\":1}"
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
        error[0] = 0;
        assert(!parseConfig(invalid[i], error, sizeof error) && error[0]);
    }
    assert(!parseConfig("{\"builtIn\":{\"fullscreen\":{\"size\":3}}}", error, sizeof error));
    assert(strstr(error, "config.builtIn.fullscreen.size"));
}

static void testFullscreenOff(void) {
    char error[512];
    Config *cfg = parseConfig(
        "{\"topInset\":32,\"topLeft\":8,"
        "\"builtIn\":{\"radius\":24,\"fullscreen\":{\"radius\":0,\"topInset\":0}},"
        "\"external\":{\"radius\":12,\"curve\":\"circular\",\"fullscreen\":{\"radius\":0,\"topInset\":0}}}",
        error, sizeof error);
    assert(cfg && hasFullscreenStyle(cfg));
    for (int builtIn = 0; builtIn <= 1; builtIn++) {
        CornerStyle full = displayStyle(cfg, builtIn, "", true);
        CornerStyle desktop = displayStyle(cfg, builtIn, "", false);
        assert(full.topInset == 0 && desktop.topInset == 32);
        for (Corner c = 0; c < CornerCount; c++) {
            assert(full.radius[c] == 0);
            assert(desktop.radius[c] == (builtIn ? 24 : 12));
        }
    }
    freeConfig(cfg);
}

static void testGeometry(void) {
    CGRect s = CGRectMake(-1280, -180, 1280, 900);
    assert(CGRectEqualToRect(cornerFrame(s, TopLeft, 16, 24), CGRectMake(-1280, -156, 32, 32)));
    assert(CGRectEqualToRect(cornerFrame(s, TopRight, 48, 32), CGRectMake(-96, -148, 96, 96)));
    assert(CGRectEqualToRect(cornerFrame(s, BottomRight, 12, 24), CGRectMake(-24, 696, 24, 24)));
    assert(CGRectIsEmpty(cornerFrame(s, BottomLeft, 0, 0)));
    assert(cornerFrame(CGRectMake(0, 0, 100, 100), TopRight, 20, 40).size.width == 30);
}
static void testPixels(void) {
    // Core Graphics bitmap row zero is the top row.
    uint8_t alpha[64][64];
    CGContextRef ctx = CGBitmapContextCreate(alpha, 64, 64, 8, 64, NULL, (CGBitmapInfo)kCGImageAlphaOnly);
    assert(ctx);
    for (Corner c = 0; c < CornerCount; c++) {
        for (int smooth = 0; smooth <= 1; smooth++) {
            drawCorner(ctx, c, 64, smooth);
            int x = (c == TopLeft || c == BottomLeft) ? 0 : 63;
            int y = (c == TopLeft || c == TopRight) ? 0 : 63;
            assert(alpha[y][x] == 255);
            assert(alpha[63-y][63-x] == 0 && alpha[32][32] == 0);
            double area = 0;
            for (int i = 0; i < 64; i++)
                for (int j = 0; j < 64; j++) area += alpha[i][j] / 255.;
            area /= 64 * 64;
            if (smooth) assert(area > .05 && area < .15);
            else assert(fabs(area - (1 - M_PI / 4)) < .005);
        }
    }
    CGContextRelease(ctx);
}

int main(void) {
    testConfig();
    testFullscreenOff();
    testGeometry();
    testPixels();
    puts("Configuration, geometry and pixel tests passed");
}
