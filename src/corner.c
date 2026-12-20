#include "corner.h"
#include <math.h>

static bool right(Corner c) { return c == TopRight || c == BottomRight; }
static bool top(Corner c) { return c == TopLeft || c == TopRight; }

CGRect cornerFrame(CGRect screen, Corner corner, CGFloat configuredRadius, CGFloat topInset) {
    CGFloat limit = floor(fmin(screen.size.width, screen.size.height - topInset) / 2);
    CGFloat r = fmin(2 * configuredRadius, limit);
    if (r <= 0) return CGRectZero;
    return CGRectMake(right(corner) ? CGRectGetMaxX(screen) - r : CGRectGetMinX(screen),
                      top(corner) ? CGRectGetMinY(screen) + topInset : CGRectGetMaxY(screen) - r,
                      r, r);
}

void drawCorner(CGContextRef ctx, Corner corner, CGFloat r, bool continuous) {
    CGContextSaveGState(ctx);
    CGContextClearRect(ctx, CGRectMake(0, 0, r, r));
    // Work in a unit square with the outer corner at the origin.
    CGContextTranslateCTM(ctx, right(corner) ? r : 0, top(corner) ? r : 0);
    CGContextScaleCTM(ctx, right(corner) ? -r : r, top(corner) ? -r : r);
    CGContextBeginPath(ctx);
    CGContextMoveToPoint(ctx, 0, 0);
    CGContextAddLineToPoint(ctx, 0, 1);
    if (continuous) {
        // Collinear end controls give zero curvature at both straight edges.
        CGContextAddCurveToPoint(ctx, 0, .5, 0, .3, .15, .15);
        CGContextAddCurveToPoint(ctx, .3, 0, .5, 0, 1, 0);
    } else {
        CGContextAddArc(ctx, 1, 1, 1, M_PI, 1.5 * M_PI, false);
    }
    CGContextClosePath(ctx);
    CGContextSetGrayFillColor(ctx, 0, 1);
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);
}

