#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum { TopLeft, TopRight, BottomLeft, BottomRight, CornerCount } Corner;
enum { MenuBarInset = -1, SafeAreaInset = -2 };

typedef struct {
    int radius[CornerCount];
    bool continuous;
    int topInset;
} CornerStyle;

typedef struct Config Config;

// NULL on error. The caller owns the returned configuration.
Config *parseConfig(const char *json, char *error, size_t capacity);
Config *loadConfig(const char *path, bool optional, char *error, size_t capacity);
void freeConfig(Config *config);
CornerStyle displayStyle(const Config *config, bool builtIn, const char *uuid, bool fullscreen);
bool hasFullscreenStyle(const Config *config);
bool hasDisplayProfiles(const Config *config);
