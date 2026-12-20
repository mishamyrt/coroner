#include "overlay.h"
#include "skylight.h"

#include <dispatch/dispatch.h>
#include <limits.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int connection;
static Config *config;
static const char *path;
static bool hidden;
static CFRunLoopSourceRef changes;
enum { SpaceChanged = 1401, FullscreenSpace = 4 };

static CGDirectDisplayID *activeDisplays(uint32_t *count) {
    if (CGGetActiveDisplayList(0, NULL, count) || !*count) return NULL;
    CGDirectDisplayID *ids = calloc(*count, sizeof(*ids));
    if (ids && CGGetActiveDisplayList(*count, ids, count)) {
        free(ids);
        return NULL;
    }
    return ids;
}

static CFStringRef displayInfo(CGDirectDisplayID id, char uuid[37], char *name, size_t capacity) {
    CFDictionaryRef info = SLSCopyDisplayInfoDictionary(id);
    if (!info) return NULL;
    CFStringRef key = CFDictionaryGetValue(info, CFSTR("kCGDisplayUUID"));
    if (key && CFGetTypeID(key) == CFStringGetTypeID() &&
        CFStringGetCString(key, uuid, 37, kCFStringEncodingASCII)) CFRetain(key);
    else key = NULL;
    if (name) {
        CFTypeRef label = CFDictionaryGetValue(info, CFSTR("DisplayProductName"));
        if (label && CFGetTypeID(label) == CFDictionaryGetTypeID())
            label = CFDictionaryGetValue(label, CFSTR("en_US"));
        if (label && CFGetTypeID(label) == CFStringGetTypeID())
            CFStringGetCString(label, name, capacity, kCFStringEncodingUTF8);
    }
    CFRelease(info);
    return key;
}

static int listDisplays(void) {
    uint32_t count;
    CGDirectDisplayID *ids = activeDisplays(&count);
    if (!ids) return 1;
    for (uint32_t i = 0; i < count; i++) {
        char uuid[37] = "", name[256] = "";
        CFStringRef key = displayInfo(ids[i], uuid, name, sizeof name);
        printf("%s  %s  %s\n", key ? uuid : "(unknown UUID)",
               CGDisplayIsBuiltin(ids[i]) ? "builtIn" : "external", name);
        if (key) CFRelease(key);
    }
    free(ids);
    return 0;
}

static double backingScale(CGDirectDisplayID id) {
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(id);
    if (!mode) return 1;
    bool retina = CGDisplayModeGetPixelWidth(mode) > CGDisplayModeGetWidth(mode);
    CGDisplayModeRelease(mode);
    return retina ? 2 : 1;
}

static int topInset(int setting, CGDirectDisplayID id, bool builtIn) {
    if (setting >= 0) return setting;
    if (setting == SafeAreaInset && !builtIn) return 0;
    uint32_t height = 0;
    if (!SLSGetDisplayMenubarHeight || SLSGetDisplayMenubarHeight(id, &height) || !height)
        height = 24;
    if (setting == MenuBarInset) return (int)height;
    // Approximate the camera strip on tall MacBook panels. The server's
    // menu height includes a one-point boundary on these displays.
    CGRect bounds = CGDisplayBounds(id);
    return height > 26 && bounds.size.height > bounds.size.width * 0.625 ? (int)height - 1 : 0;
}

static bool fullscreen(CFStringRef key) {
    uint64_t space = key ? SLSManagedDisplayGetCurrentSpace(connection, key) : 0;
    if (!space) space = SLSManagedDisplayGetCurrentSpace(connection, CFSTR("Main"));
    return space && SLSSpaceGetType(connection, space) == FullscreenSpace;
}

static bool refresh(const Config *cfg, bool hide) {
    if (hide) return replaceOverlays(connection, NULL, 0);
    uint32_t count;
    CGDirectDisplayID *ids = activeDisplays(&count);
    if (!ids) {
        fprintf(stderr, "Cannot enumerate active displays\n");
        return false;
    }
    Overlay *next = calloc(count, CornerCount * sizeof(*next));
    if (!next) {
        free(ids);
        return false;
    }
    size_t length = 0;
    for (uint32_t i = 0; i < count; i++) {
        CGDirectDisplayID id = ids[i];
        if (CGDisplayMirrorsDisplay(id) != kCGNullDirectDisplay) continue;
        bool builtIn = CGDisplayIsBuiltin(id);
        char uuid[37] = "";
        CFStringRef key = NULL;
        if (hasFullscreenStyle(cfg) || hasDisplayProfiles(cfg))
            key = displayInfo(id, uuid, NULL, 0);
        CornerStyle style = displayStyle(cfg, builtIn, uuid, hasFullscreenStyle(cfg) && fullscreen(key));
        if (key) CFRelease(key);
        CGRect screen = CGDisplayBounds(id);
        int inset = topInset(style.topInset, id, builtIn);
        double scale = backingScale(id);
        for (Corner c = 0; c < CornerCount; c++) {
            CGRect frame = cornerFrame(screen, c, style.radius[c], inset);
            if (CGRectIsEmpty(frame)) continue;
            next[length++] = (Overlay){.display = id, .corner = c, .frame = frame,
                                       .scale = scale, .continuous = style.continuous};
        }
    }
    free(ids);
    return replaceOverlays(connection, next, length);
}

// SkyLight and display callbacks can run off the main thread. A run loop
// source coalesces bursts and serializes refreshes with the signal handlers.
static void applyChanges(void *context) {
    (void)context;
    if (!hidden) refresh(config, false);
}

static void requestRefresh(void) {
    CFRunLoopSourceSignal(changes);
    CFRunLoopWakeUp(CFRunLoopGetMain());
}

static void displayChanged(CGDirectDisplayID id, CGDisplayChangeSummaryFlags flags, void *ctx) {
    (void)id;
    (void)ctx;
    if (!(flags & kCGDisplayBeginConfigurationFlag)) requestRefresh();
}

static void spaceChanged(uint32_t type, void *data, size_t length, void *context, int cid) {
    (void)type;
    (void)data;
    (void)length;
    (void)context;
    (void)cid;
    requestRefresh();
}

// Without NSApplication we must drain our WindowServer connection ourselves.
// Pulling the next event also dispatches pending SkyLight notifications, even
// when there is no input event to return.
static void drainEvents(CFMachPortRef port, void *message, CFIndex size, void *context) {
    (void)port;
    (void)message;
    (void)size;
    (void)context;
    CGEventRef event;
    while ((event = CGEventCreateNextEvent(connection))) CFRelease(event);
}

static CFRunLoopSourceRef createEventSource(void) {
    mach_port_t port = MACH_PORT_NULL;
    if (SLSGetEventPort(connection, &port) || !MACH_PORT_VALID(port)) return NULL;
    CFMachPortRef events = CFMachPortCreateWithPort(NULL, port, drainEvents, NULL, NULL);
    if (!events) return NULL;
    CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL, events, 0);
    CFRelease(events);
    return source;
}

static void watchSpaces(bool enable) {
    static CFRunLoopSourceRef source;
    if (enable == (source != NULL)) return;
    if (!enable) {
        CGError status = SLSRemoveConnectionNotifyProc(connection, spaceChanged, SpaceChanged, NULL);
        if (status) {
            fprintf(stderr, "Cannot stop Space notifications (SkyLight error %d)\n", status);
            return;
        }
        CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
        CFRelease(source);
        source = NULL;
        return;
    }

    source = createEventSource();
    if (!source) {
        fprintf(stderr, "Cannot listen for WindowServer events\n");
        return;
    }
    CGError status = SLSRegisterConnectionNotifyProc(connection, spaceChanged, SpaceChanged, NULL);
    if (status) {
        fprintf(stderr, "Cannot start Space notifications (SkyLight error %d)\n", status);
        CFRelease(source);
        source = NULL;
        return;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
}

static void reload(void) {
    char error[512];
    Config *updated = loadConfig(path, false, error, sizeof error);
    if (!updated) {
        fprintf(stderr, "%s: %s (keeping previous settings)\n", path, error);
    } else if (refresh(updated, hidden)) {
        freeConfig(config);
        config = updated;
        watchSpaces(!hidden && hasFullscreenStyle(config));
    } else freeConfig(updated);
}

static void observe(int number, dispatch_block_t action) {
    signal(number, SIG_IGN);
    dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, number, 0,
                                                       dispatch_get_main_queue());
    dispatch_source_set_event_handler(source, action);
    dispatch_resume(source);
}

static const char usage[] =
    "Usage: coroner [--config FILE] [--check] | --list-displays | --version | --help\n"
    "Default: ~/.config/coroner/config.json (or $XDG_CONFIG_HOME/coroner/config.json)\n"
    "Signals: SIGHUP reloads settings, SIGUSR1 toggles corners, SIGTERM exits.\n";

static const char *defaultPath(void) {
    static char buffer[PATH_MAX];
    const char *dir = getenv("XDG_CONFIG_HOME");
    const char *suffix = "/coroner/config.json";
    if (!dir || dir[0] != '/') {
        dir = getenv("HOME");
        if (!dir || dir[0] != '/') {
            struct passwd *pw = getpwuid(getuid());
            if (!pw) return NULL;
            dir = pw->pw_dir;
        }
        suffix = "/.config/coroner/config.json";
    }
    int length = snprintf(buffer, sizeof buffer, "%s%s", dir, suffix);
    return length > 0 && (size_t)length < sizeof buffer ? buffer : NULL;
}

int main(int argc, char **argv) {
    bool check = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help")) {
            fputs(usage, stdout);
            return 0;
        } else if (argc == 2 && !strcmp(argv[i], "--version")) {
            puts(APP_VERSION);
            return 0;
        } else if (argc == 2 && !strcmp(argv[i], "--list-displays")) {
            return listDisplays();
        } else if (!strcmp(argv[i], "--check")) {
            check = true;
        } else if (!strcmp(argv[i], "--config") && i + 1 < argc && !path) {
            path = argv[++i];
        } else {
            fputs(usage, stderr);
            return 2;
        }
    }
    bool optional = !path && !check;
    if (!path) path = defaultPath();
    if (!path) {
        fprintf(stderr, "Cannot resolve config path\n");
        return 1;
    }
    char error[512];
    config = loadConfig(path, optional, error, sizeof error);
    if (!config) {
        fprintf(stderr, "%s: %s\n", path, error);
        return 1;
    }
    if (check) {
        freeConfig(config);
        puts("OK");
        return 0;
    }
    connection = SLSMainConnectionID();
    if (!connection) {
        fprintf(stderr, "Cannot connect to WindowServer\n");
        return 1;
    }
    CFRunLoopSourceContext context = {.perform = applyChanges};
    changes = CFRunLoopSourceCreate(NULL, 0, &context);
    CFRunLoopAddSource(CFRunLoopGetMain(), changes, kCFRunLoopDefaultMode);
    if (CGDisplayRegisterReconfigurationCallback(displayChanged, NULL))
        fprintf(stderr, "Cannot subscribe to display changes\n");
    observe(SIGHUP, ^{ reload(); });
    observe(SIGUSR1, ^{
        if (refresh(config, !hidden)) {
            hidden = !hidden;
            watchSpaces(!hidden && hasFullscreenStyle(config));
        }
    });
    watchSpaces(hasFullscreenStyle(config));
    if (!refresh(config, false)) return 1;
    CFRunLoopRun();
    return 0;
}
