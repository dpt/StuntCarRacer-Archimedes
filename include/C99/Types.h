/* Types.h
 *
 * ISO C99 compatibility.
 *
 * Copyright (c) David Thomas, 2020-2026. <dave@davespace.co.uk>
 */

#ifndef C99_TYPES_H
#define C99_TYPES_H

#include <stdint.h>

/* Number of elements in an array */
#ifndef NELEMS
#define NELEMS(a) (sizeof(a) / sizeof((a)[0]))
#endif

/* Shorthand types */
typedef int32_t s32;
typedef int16_t s16;
typedef int8_t s8;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;

#endif /* C99_TYPES_H */
