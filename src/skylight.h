#pragma once

#include <CoreGraphics/CoreGraphics.h>

// Private ABI. Keep declarations here so changes in macOS are easy to audit.
extern int SLSMainConnectionID(void);
extern CGError SLSGetEventPort(int, mach_port_t *);
extern CGEventRef CGEventCreateNextEvent(int);
extern CGError CGSNewRegionWithRect(CGRect *, CFTypeRef *);
extern CFTypeRef CGRegionCreateEmptyRegion(void);
extern CGError SLSNewWindowWithOpaqueShapeAndContext(int, int, CFTypeRef, CFTypeRef, int,
                                                     uint64_t *, float, float, int,
                                                     CGWindowID *, void *);
extern CGError SLSSetWindowResolution(int, CGWindowID, double);
extern CGError SLSSetWindowOpacity(int, CGWindowID, bool);
extern CGError SLSSetWindowLevel(int, CGWindowID, int);
extern CGError SLSOrderWindow(int, CGWindowID, int, CGWindowID);
extern CGError SLSReleaseWindow(int, CGWindowID);
extern CGError SLSFlushWindowContentRegion(int, CGWindowID, void *);
extern CGContextRef SLWindowContextCreate(int, CGWindowID, CFDictionaryRef);
extern CGError SLSWindowSetShadowProperties(CGWindowID, CFDictionaryRef);
extern CGError SLSGetDisplayMenubarHeight(CGDirectDisplayID, uint32_t *) __attribute__((weak_import));
extern CFDictionaryRef SLSCopyDisplayInfoDictionary(CGDirectDisplayID);
extern uint64_t SLSManagedDisplayGetCurrentSpace(int, CFStringRef);
extern int SLSSpaceGetType(int, uint64_t);
typedef void (*SpaceCallback)(uint32_t, void *, size_t, void *, int);
extern CGError SLSRegisterConnectionNotifyProc(int, SpaceCallback, uint32_t, void *);
extern CGError SLSRemoveConnectionNotifyProc(int, SpaceCallback, uint32_t, void *);
extern CGError SLSSetMouseEventEnableFlags(int, CGWindowID, bool);
