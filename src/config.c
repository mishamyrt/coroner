#include "config.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uuid/uuid.h>

// The config grammar only needs nested objects, ASCII option names, enum
// strings and integer-valued numbers. Parse directly into sparse overrides.
typedef enum { Radius = CornerCount, Curve, Inset, Full, BuiltIn, External, Displays, KeyCount } Key;
static const char *const keys[] = {
    "topLeft", "topRight", "bottomLeft", "bottomRight", "radius", "curve",
    "topInset", "fullscreen", "builtIn", "external", "displays"
};

typedef struct {
    unsigned fields;
    int value[Full];
} Options;

typedef struct { Options desktop, fullscreen; } Profile;
typedef struct { char uuid[37]; Profile profile; } Display;

struct Config {
    Profile defaults, builtIn, external;
    Display *displays;
    size_t count;
    bool watchSpaces;
};

typedef struct {
    const char *start, *p;
    char *error;
    size_t capacity;
    Config *config;
} Parser;

static bool fail(Parser *p, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    vsnprintf(p->error, p->capacity, format, ap);
    va_end(ap);
    return false;
}

static bool take(Parser *p, char c) {
    p->p += strspn(p->p, " \n\t\r");
    if (*p->p != c) return false;
    ++p->p;
    return true;
}

static bool word(Parser *p, char out[64]) {
    if (!take(p, '"')) return false;
    size_t n = 0;
    while (*p->p && *p->p != '"') {
        unsigned c = (unsigned char)*p->p++;
        if (c == '\\') {
            if (*p->p != 'u') return false;
            p->p++;
            c = 0;
            for (int i = 0; i < 4; i++) {
                const char *digits = "0123456789abcdefABCDEF";
                const char *digit = strchr(digits, *p->p);
                if (!digit || !*p->p) return false;
                unsigned d = (unsigned)(digit - digits);
                c = c * 16 + (d < 16 ? d : d - 6);
                p->p++;
            }
        }
        if (c < 32 || c > 126 || n >= 63) return false;
        out[n++] = (char)c;
    }
    out[n] = 0;
    return take(p, '"');
}

static bool sizeValue(Parser *p, int *out) {
    const char *s = p->p;
    if (*s == '-') s++;
    size_t digits = strspn(s, "0123456789");
    if (!digits || (*s == '0' && digits > 1)) return false;
    s += digits;
    if (*s == '.') {
        size_t fraction = strspn(++s, "0123456789");
        if (!fraction) return false;
        s += fraction;
    }
    if (*s == 'e' || *s == 'E') {
        s++;
        if (*s == '+' || *s == '-') s++;
        size_t exponent = strspn(s, "0123456789");
        if (!exponent) return false;
        s += exponent;
    }
    char *end;
    errno = 0;
    double value = strtod(p->p, &end);
    if (errno || end != s || value < 0 || value > 256 || value != (int)value) return false;
    p->p = s;
    *out = (int)value;
    return true;
}

static bool object(Parser *p, Profile *profile, bool full, const char *path);

static bool displayEntry(Parser *p, const char *key, const char *path) {
    uuid_t uuid;
    if (uuid_parse(key, uuid)) return fail(p, "%s: invalid display UUID", path);
    Config *cfg = p->config;
    for (size_t i = 0; i < cfg->count; i++)
        if (!strcasecmp(cfg->displays[i].uuid, key)) return fail(p, "%s: duplicate display", path);
    Display *list = realloc(cfg->displays, (cfg->count + 1) * sizeof(Display));
    if (!list) return fail(p, "Out of memory");
    cfg->displays = list;
    Display *display = &list[cfg->count++];
    *display = (Display){0};
    uuid_unparse_upper(uuid, display->uuid);
    return object(p, &display->profile, false, path);
}

static bool field(Parser *p, Profile *profile, bool full, const char *name, const char *path) {
    Config *cfg = p->config;
    if (!profile) return displayEntry(p, name, path);
    Options *o = full ? &profile->fullscreen : &profile->desktop;
    Key k = 0;
    while (k < KeyCount && strcmp(name, keys[k])) k++;
    if (k == KeyCount || (full && k >= Full) || (profile != &cfg->defaults && k > Full))
        return fail(p, "%s: unknown option", path);
    if (o->fields & (1u << k)) return fail(p, "%s: duplicate option", path);
    o->fields |= 1u << k;
    if (k == Displays) return object(p, NULL, false, path);
    if (k == BuiltIn) return object(p, &cfg->builtIn, false, path);
    if (k == External) return object(p, &cfg->external, false, path);
    if (k == Full) {
        cfg->watchSpaces = true;
        return object(p, profile, true, path);
    }
    char value[64];
    if (k == Curve) {
        if (!word(p, value) || (strcmp(value, "circular") && strcmp(value, "continuous")))
            return fail(p, "%s: expected circular or continuous", path);
        o->value[k] = !strcmp(value, "continuous");
    } else if (k == Inset && *p->p == '"') {
        if (!word(p, value) || (strcmp(value, "menuBar") && strcmp(value, "safeArea")))
            return fail(p, "%s: expected menuBar, safeArea or an integer from 0 to 256", path);
        o->value[k] = !strcmp(value, "menuBar") ? MenuBarInset : SafeAreaInset;
    } else if (!sizeValue(p, &o->value[k])) {
        return fail(p, "%s: expected an integer from 0 to 256", path);
    }
    return true;
}

static bool object(Parser *p, Profile *profile, bool full, const char *path) {
    if (!take(p, '{')) return fail(p, "%s: expected an object", path);
    if (take(p, '}')) return true;
    do {
        char name[64], sub[256];
        if (!word(p, name) || !take(p, ':'))
            return fail(p, "%s: expected a key and ':' at byte %td", path, p->p - p->start);
        snprintf(sub, sizeof sub, "%s.%s", path, name);
        p->p += strspn(p->p, " \n\t\r");
        if (!field(p, profile, full, name, sub)) return false;
        if (take(p, '}')) return true;
    } while (take(p, ','));
    return fail(p, "%s: expected ',' or '}' at byte %td", path, p->p - p->start);
}

void freeConfig(Config *config) {
    if (config) free(config->displays);
    free(config);
}

Config *parseConfig(const char *json, char *error, size_t capacity) {
    Parser p = {json, json, error, capacity, calloc(1, sizeof(Config))};
    if (!p.config) {
        fail(&p, "Out of memory");
        return NULL;
    }
    if (object(&p, &p.config->defaults, false, "config")) {
        if (take(&p, '\0')) return p.config;
        fail(&p, "Unexpected input at byte %td", p.p - p.start);
    }
    freeConfig(p.config);
    return NULL;
}

Config *loadConfig(const char *path, bool optional, char *error, size_t capacity) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (optional && errno == ENOENT) return parseConfig("{}", error, capacity);
        snprintf(error, capacity, "%s", strerror(errno));
        return NULL;
    }
    char *text = NULL;
    size_t size = 0;
    ssize_t n = getdelim(&text, &size, '\0', f);
    Config *config = NULL;
    if (ferror(f)) snprintf(error, capacity, "%s", strerror(errno));
    else if (n <= 0 || text[n-1] == '\0') snprintf(error, capacity, "Empty file or embedded NUL");
    else config = parseConfig(text, error, capacity);
    free(text);
    fclose(f);
    return config;
}

static void apply(CornerStyle *style, const Options *o) {
    for (int c = 0; c < CornerCount; c++) {
        if (o->fields & (1u << c)) style->radius[c] = o->value[c];
        else if (o->fields & (1u << Radius)) style->radius[c] = o->value[Radius];
    }
    if (o->fields & (1u << Curve)) style->continuous = o->value[Curve];
    if (o->fields & (1u << Inset)) style->topInset = o->value[Inset];
}

CornerStyle displayStyle(const Config *cfg, bool builtIn, const char *uuid, bool fullscreen) {
    CornerStyle style = {.radius = {16, 16, 16, 16}, .continuous = true};
    const Profile *kind = builtIn ? &cfg->builtIn : &cfg->external;
    const Profile *specific = NULL;
    for (size_t i = 0; i < cfg->count; i++)
        if (!strcasecmp(cfg->displays[i].uuid, uuid)) specific = &cfg->displays[i].profile;
    apply(&style, &cfg->defaults.desktop);
    apply(&style, &kind->desktop);
    if (specific) apply(&style, &specific->desktop);
    if (fullscreen) {
        apply(&style, &cfg->defaults.fullscreen);
        apply(&style, &kind->fullscreen);
        if (specific) apply(&style, &specific->fullscreen);
    }
    return style;
}

bool hasFullscreenStyle(const Config *config) {
    return config->watchSpaces;
}

bool hasDisplayProfiles(const Config *config) {
    return config->count != 0;
}
