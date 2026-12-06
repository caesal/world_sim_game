#include "platform/platform_resource.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef __APPLE__
#include <limits.h>
#include <mach-o/dyld.h>
#include <unistd.h>
#else
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#endif

static char resource_root[PATH_MAX];
static char executable_path[PATH_MAX];
static char last_error[256];
static int initialized;

static int fail(char *error, size_t error_size, const char *message) {
    snprintf(last_error, sizeof(last_error), "%s", message ? message : "resource error");
    if (error && error_size > 0) snprintf(error, error_size, "%s", last_error);
    return 0;
}

static int fail_errno(char *error, size_t error_size, const char *prefix) {
    char message[256];
    snprintf(message, sizeof(message), "%s: %s", prefix, strerror(errno));
    return fail(error, error_size, message);
}

static int copy_checked(char *out, size_t out_size, const char *value,
                        char *error, size_t error_size) {
    size_t length;
    if (!out || out_size == 0 || !value) {
        return fail(error, error_size, "invalid resource path output");
    }
    length = strlen(value);
    if (length >= out_size) {
        return fail(error, error_size, "resource path exceeds output buffer");
    }
    memcpy(out, value, length + 1);
    return 1;
}

#ifdef __APPLE__
static int executable_directory(char *out, size_t out_size) {
    const char *slash = strrchr(executable_path, '/');
    size_t length;
    if (!slash) return 0;
    length = (size_t)(slash - executable_path);
    if (length == 0 || length >= out_size) return 0;
    memcpy(out, executable_path, length);
    out[length] = '\0';
    return 1;
}

static int initialize_apple(char *error, size_t error_size) {
    char raw_path[PATH_MAX];
    char executable_dir[PATH_MAX];
    char candidate[PATH_MAX];
    uint32_t size = (uint32_t)sizeof(raw_path);
    int written;

    if (_NSGetExecutablePath(raw_path, &size) != 0) {
        return fail(error, error_size, "executable path exceeds PATH_MAX");
    }
    if (!realpath(raw_path, executable_path)) {
        return fail_errno(error, error_size, "realpath executable");
    }
    if (!executable_directory(executable_dir, sizeof(executable_dir))) {
        return fail(error, error_size, "cannot determine executable directory");
    }
    if (strstr(executable_path, "/Contents/MacOS/")) {
        written = snprintf(candidate, sizeof(candidate), "%s/../Resources",
                           executable_dir);
        if (written < 0 || (size_t)written >= sizeof(candidate)) {
            return fail(error, error_size, "bundle resource path exceeds PATH_MAX");
        }
        if (!realpath(candidate, resource_root)) {
            return fail_errno(error, error_size, "bundle Resources missing");
        }
    } else if (!realpath(executable_dir, resource_root)) {
        return fail_errno(error, error_size, "repo resource root missing");
    }
    return 1;
}

static int safe_relative_path(const char *path) {
    const char *part = path;
    if (!path || !path[0] || path[0] == '/') return 0;
    while (*part) {
        const char *end = strchr(part, '/');
        size_t length = end ? (size_t)(end - part) : strlen(part);
        if (length == 0 || (length == 1 && part[0] == '.') ||
            (length == 2 && part[0] == '.' && part[1] == '.')) return 0;
        if (!end) break;
        part = end + 1;
    }
    return 1;
}
#endif

int platform_resource_init(char *error, size_t error_size) {
    if (initialized) return 1;
    last_error[0] = '\0';
#ifdef __APPLE__
    if (!initialize_apple(error, error_size)) return 0;
#else
    snprintf(resource_root, sizeof(resource_root), ".");
    executable_path[0] = '\0';
#endif
    initialized = 1;
    return 1;
}

const char *platform_resource_root(void) {
    if (!initialized) platform_resource_init(NULL, 0);
    return initialized ? resource_root : "";
}

const char *platform_resource_executable(void) {
    if (!initialized) platform_resource_init(NULL, 0);
    return initialized ? executable_path : "";
}

const char *platform_resource_last_error(void) {
    return last_error;
}

int platform_resource_path(const char *relative_path, char *out,
                           size_t out_size, char *error,
                           size_t error_size) {
    struct stat info;
    char candidate[PATH_MAX];
#ifdef __APPLE__
    char resolved[PATH_MAX];
#endif
    int written;
    if (!platform_resource_init(error, error_size)) return 0;
#ifdef __APPLE__
    if (!safe_relative_path(relative_path)) {
        return fail(error, error_size, "resource path must be safe and relative");
    }
    written = snprintf(candidate, sizeof(candidate), "%s/%s", resource_root,
                       relative_path);
    if (written < 0 || (size_t)written >= sizeof(candidate)) {
        return fail(error, error_size, "joined resource path exceeds PATH_MAX");
    }
    if (!realpath(candidate, resolved)) {
        char message[256];
        snprintf(message, sizeof(message), "resource missing: %s (%s)",
                 relative_path, strerror(errno));
        return fail(error, error_size, message);
    }
    if (strncmp(resolved, resource_root, strlen(resource_root)) != 0 ||
        (resolved[strlen(resource_root)] != '/' &&
         resolved[strlen(resource_root)] != '\0')) {
        return fail(error, error_size, "resource resolves outside resource root");
    }
    if (!copy_checked(candidate, sizeof(candidate), resolved, error,
                      error_size)) return 0;
#else
    if (!relative_path || !relative_path[0]) {
        return fail(error, error_size, "resource path is empty");
    }
    written = snprintf(candidate, sizeof(candidate), "%s", relative_path);
    if (written < 0 || (size_t)written >= sizeof(candidate)) {
        return fail(error, error_size, "resource path exceeds PATH_MAX");
    }
#endif
    if (stat(candidate, &info) != 0 || !S_ISREG(info.st_mode)) {
        char message[256];
        snprintf(message, sizeof(message), "resource is not a file: %s",
                 relative_path ? relative_path : "");
        return fail(error, error_size, message);
    }
    return copy_checked(out, out_size, candidate, error, error_size);
}

int platform_resource_exists(const char *relative_path) {
    char path[PATH_MAX];
    return platform_resource_path(relative_path, path, sizeof(path), NULL, 0);
}
