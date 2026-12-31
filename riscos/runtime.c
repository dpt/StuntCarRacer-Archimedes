/* runtime.c -- the compiler support routines GCC expects, for ARMv2 */

typedef unsigned int  uint;
typedef unsigned long size_type;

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

  q = divide(n < 0 ? -(uint) n : (uint) n, d < 0 ? -(uint) d : (uint) d, &rem);
  return (n ^ d) < 0 ? -(int) q : (int) q;
}

/* These return the remainder in r1 as well, hence the 64-bit results. */
unsigned long long __aeabi_uidivmod(uint n, uint d)
{
  uint rem;
  uint q;

  q = divide(n, d, &rem);
  return ((unsigned long long) rem << 32) | q;
}

unsigned long long __aeabi_idivmod(int n, int d)
{
  int q;

  q = __aeabi_idiv(n, d);
  return ((unsigned long long) (uint) (n - q * d) << 32) | (uint) q;
}

void *memcpy(void *dst, const void *src, size_type n)
{
  char       *d;
  const char *s;

  d = dst;
  s = src;
  while (n--)
    *d++ = *s++;
  return dst;
}

void *memset(void *dst, int c, size_type n)
{
  char *d;

  d = dst;
  while (n--)
    *d++ = c;
  return dst;
}
