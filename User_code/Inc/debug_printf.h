#ifndef DEBUG_PRINTF_H
#define DEBUG_PRINTF_H

#include <stdio.h>

#ifdef DEBUG
#define DEBUG_PRINTF(...) printf(__VA_ARGS__)
#else
#define DEBUG_PRINTF(...) ((void)0)
#endif

#endif /* DEBUG_PRINTF_H */
