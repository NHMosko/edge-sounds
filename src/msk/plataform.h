#ifndef PLATAFORM_H
#define PLATAFORM_H

#include "defines.h"

// INFO: memory functions that are expected to be provided
void *memcpy(void *dest, const void *src, size_t n);
void *memmove(void *dest, const void *src, size_t n);
void *memset(void *s, int c, size_t n);

#endif // PLATAFORM_H
