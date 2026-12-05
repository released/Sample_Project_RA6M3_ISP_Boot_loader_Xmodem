#ifndef RA6M3_BOOT_MEMORY_H
#define RA6M3_BOOT_MEMORY_H

#include <stddef.h>
#include <stdint.h>

void Ra6m3BootCopyWords(volatile uint32_t *destination,
                       const uint32_t *source, size_t word_count);

#endif
