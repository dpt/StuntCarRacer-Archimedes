/**
 * runtime.c
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * The compiler support routines GCC expects, for ARMv2, and the few C library
 * routines that the game uses
 */

#include <stdlib.h>
#include <string.h>

#define STACK_SIZE 0x4000 /* kept free below the end of memory */

typedef unsigned int uint;

/* Four words, which GCC copies with one LDM and one STM */
typedef struct
{
  uint w[4];
} quad_t;

extern char  __bss_end[];
extern char *memory_end; /* crt0.s sets this */

/* ponytail: one bit per step, unroll in assembler if profiling shows it */
static uint divide(uint n, uint d, uint *rem)
{
  uint q;
  uint bit;

  q = 0;
  if (d != 0)
  {
    bit = 1;
    while (d < n && !(d & 0x80000000u))
    {
      d   <<= 1;
      bit <<= 1;
    }
    while (bit)
    {
      if (n >= d)
      {
        n -= d;
        q |= bit;
      }
      d   >>= 1;
      bit >>= 1;
    }
  }
  *rem = n;
  return q;
}

uint __aeabi_uidiv(uint n, uint d)
{
  uint rem;

  return divide(n, d, &rem);
}

int __aeabi_idiv(int n, int d)
{
  uint rem;
  uint q;

  q = divide(n < 0 ? -(uint)n : (uint)n, d < 0 ? -(uint)d : (uint)d, &rem);
  return (n ^ d) < 0 ? -(int)q : (int)q;
}

/* These return the remainder in r1 as well, hence the 64-bit results. */
unsigned long long __aeabi_uidivmod(uint n, uint d)
{
  uint rem;
  uint q;

  q = divide(n, d, &rem);
  return ((unsigned long long)rem << 32) | q;
}

unsigned long long __aeabi_idivmod(int n, int d)
{
  int q;

  q = __aeabi_idiv(n, d);
  return ((unsigned long long)(uint)(n - q * d) << 32) | (uint)q;
}

void *memcpy(void *dst, const void *src, size_t n)
{
  char       *d;
  const char *s;

  d = dst;
  s = src;
  if ((((uint)d | (uint)s) & 3) == 0)
    for (; n >= sizeof(quad_t); n -= sizeof(quad_t))
    {
      *(quad_t *)d  = *(const quad_t *)s;
      d            += sizeof(quad_t);
      s            += sizeof(quad_t);
    }
  while (n--)
    *d++ = *s++;
  return dst;
}

void *memset(void *dst, int c, size_t n)
{
  char  *d;
  quad_t quad;

  d = dst;
  if (((uint)d & 3) == 0)
  {
    quad.w[0] = (c & 0xff) * 0x01010101u;
    quad.w[1] = quad.w[0];
    quad.w[2] = quad.w[0];
    quad.w[3] = quad.w[0];
    for (; n >= sizeof(quad_t); n -= sizeof(quad_t))
    {
      *(quad_t *)d  = quad;
      d            += sizeof(quad_t);
    }
  }
  while (n--)
    *d++ = c;
  return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
  const unsigned char *p;
  const unsigned char *q;

  p = a;
  q = b;
  for (; n; n--, p++, q++)
    if (*p != *q)
      return *p - *q;
  return 0;
}

/* ponytail: blocks are never freed; the game allocates only at the start */
void *malloc(size_t size)
{
  static char *next;

  char *block;

  if (next == NULL)
    next = __bss_end;
  size = (size + 3) & ~3u;
  if (size > (size_t)(memory_end - STACK_SIZE - next))
    return NULL;
  block  = next;
  next  += size;
  return block;
}

void free(void *block)
{
  (void)block;
}
