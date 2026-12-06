#ifndef WORLD_SIM_PLATFORM_RESOURCE_H
#define WORLD_SIM_PLATFORM_RESOURCE_H

#include <stddef.h>

int platform_resource_init(char *error, size_t error_size);
const char *platform_resource_root(void);
const char *platform_resource_executable(void);
const char *platform_resource_last_error(void);
int platform_resource_path(const char *relative_path, char *out,
                           size_t out_size, char *error,
                           size_t error_size);
int platform_resource_exists(const char *relative_path);

#endif
