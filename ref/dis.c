/*
 * Print "address size mnemonic operands" for every even address of the
 * game's code hunk, for symbols.py. Usage: dis SLAVE
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m68k.h"

static unsigned char *code;
static unsigned int   code_size;

static unsigned int be32(const unsigned char *p)
{
    return (unsigned int) p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

unsigned int m68k_read_disassembler_16(unsigned int a)
{
    return a + 1 < code_size ? code[a] << 8 | code[a + 1] : 0;
}

unsigned int m68k_read_disassembler_32(unsigned int a)
{
    return m68k_read_disassembler_16(a) << 16 | m68k_read_disassembler_16(a + 2);
}

/* The disassembler links against the CPU core, which wants these. */
unsigned int m68k_read_memory_8(unsigned int a) { (void) a; return 0; }
unsigned int m68k_read_memory_16(unsigned int a) { (void) a; return 0; }
unsigned int m68k_read_memory_32(unsigned int a) { (void) a; return 0; }
void m68k_write_memory_8(unsigned int a, unsigned int v) { (void) a; (void) v; }
void m68k_write_memory_16(unsigned int a, unsigned int v) { (void) a; (void) v; }
void m68k_write_memory_32(unsigned int a, unsigned int v) { (void) a; (void) v; }

int main(int argc, char **argv)
{
    static unsigned char buf[1 << 20];
    char          text[200];
    unsigned int  p, a, n;
    size_t        size;
    FILE         *f;

    f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (f == NULL) { fprintf(stderr, "usage: dis SLAVE\n"); return 2; }
    size = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    for (p = 4; p + 24 < size && be32(buf + p) != 0x3f3; p += 2) ;
    p += 20 + be32(buf + p + 8) * 4;
    if (p + 8 > size || be32(buf + p) != 0x3e9) { fprintf(stderr, "dis: no code hunk\n"); return 1; }
    code_size = be32(buf + p + 4) * 4;
    code = buf + p + 8;
    if (p + 8 + code_size > size) { fprintf(stderr, "dis: truncated\n"); return 1; }
    for (a = 0; a < code_size; a += 2) {
        n = m68k_disassemble(text, a, M68K_CPU_TYPE_68000);
        printf("%x %u %s\n", a, n & 0xff, text);
    }
    return 0;
}
