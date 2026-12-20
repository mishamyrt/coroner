#pragma once

#include <CoreGraphics/CoreGraphics.h>
#include "config.h"

// Each radius unit spans two logical points. Insets are already in points.
CGRect cornerFrame(CGRect screen, Corner corner, CGFloat configuredRadius, CGFloat topInset);
void drawCorner(CGContextRef context, Corner corner, CGFloat radius, bool continuous);
