#pragma once
/* Last good data in flash (NVS namespace "cache"), so a restart while a feed is down
 * still has something to show. Each entry is tagged with its size: after an update
 * that changes a struct, the old entry is ignored. */
#include <stdbool.h>
#include <stddef.h>

bool cache_load(const char *key, void *data, size_t size);
void cache_save(const char *key, const void *data, size_t size);
