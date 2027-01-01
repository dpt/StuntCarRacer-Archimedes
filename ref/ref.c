/*
 * Reference runner: the original 68000 game under Musashi with just enough
 * Amiga hardware for this program (it never uses the blitter).
 *
 * Usage: ref SLAVE GAMEDATA SCRIPT OUTDIR
 *
 * SLAVE is the release WHDLoad slave, which embeds the assembled game as an
 * Amiga executable. GAMEDATA comes from tools/extract.py.
 *
 * Script lines (time is in 50 Hz frames; # starts a comment):
 *   speed N       CPU speed as a multiple of a stock Amiga 500
 *   wait N        run N frames
 *   down HEX      press a key (Amiga raw key code)
 *   up HEX        release a key
 *   joy [udlrf]   set the joystick; no letters centres it
 *   shot NAME     write OUTDIR/NAME.png
 *   mem NAME      write OUTDIR/NAME.mem, all of memory
 *
 * At the end, OUTDIR/access.bin holds one byte per game data byte: the ways
 * in which the program used it (see A_*).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "m68k.h"

#define MEM_SIZE     0x200000
#define CHIP_BASE    0x2000
#define FAST_BASE    0x80000
#define STUB         0x1000      /* moveq #0,d0; rts */
#define MAX_HUNKS    8
#define FRAME_CYCLES 141876      /* 7.09379 MHz / 50 */
#define SLICE        256
#define GAME_SIZE    408540
#define BLOCK        1024

#define A_READ8   0x01
#define A_READ16  0x02
#define A_READ32  0x04
#define A_WRITE8  0x08
#define A_WRITE16 0x10
#define A_WRITE32 0x20
#define A_LOW     0x40           /* seen as a non-first byte of an access */

#define INT_PORTS 0x0008
#define INT_VERTB 0x0020
#define INT_EXTER 0x2000

static uint8_t  mem[MEM_SIZE];
static uint8_t  access_map[GAME_SIZE];
static uint8_t  written[GAME_SIZE / BLOCK + 1];     /* blocks written; tests clear it */
static uint32_t hunk_base[MAX_HUNKS];
static uint32_t game_base;
static int      speed = 1;

static uint16_t intena, intreq, dmacon, joy1dat;
static int      fire;
static uint8_t  icr_a, icr_b, sdr;
static uint8_t  latch_lo[2], latch_hi[2];
static int      timer[2];        /* cycles left on each CIA's timer B, 0 = off */
static struct { uint32_t len, per; int left; } aud[4];
static uint16_t aud_regs[4][4];
static int      unmapped;

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t) p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static void put32(uint32_t a, uint32_t v)
{
    mem[a] = v >> 24;
    mem[a + 1] = v >> 16;
    mem[a + 2] = v >> 8;
    mem[a + 3] = v;
}

static void die(const char *what)
{
    fprintf(stderr, "ref: %s (pc %06x)\n", what, m68k_get_reg(NULL, M68K_REG_PPC));
    exit(1);
}

static void *load(const char *path, long *size)
{
    FILE *f;
    void *p;

    f = fopen(path, "rb");
    if (f == NULL) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);
    p = malloc(*size + 1);
    if (p == NULL || fread(p, 1, *size, f) != (size_t) *size) die("cannot read file");
    fclose(f);
    ((char *) p)[*size] = 0;
    return p;
}

static void save(const char *dir, const char *name, const char *ext, const void *p, size_t n)
{
    char  path[1024];
    FILE *f;

    snprintf(path, sizeof(path), "%s/%s%s", dir, name, ext);
    f = fopen(path, "wb");
    if (f == NULL || fwrite(p, 1, n, f) != n || fclose(f)) { perror(path); exit(1); }
}

/* ---- Interrupts ---- */

static void update_irq(void)
{
    static const uint8_t level[14] = { 1, 1, 1, 2, 3, 3, 3, 4, 4, 4, 4, 5, 5, 6 };
    int                  pending, i, l;

    l = 0;
    if (icr_a & 0x80) intreq |= INT_PORTS;
    if (icr_b & 0x80) intreq |= INT_EXTER;
    pending = (intena & 0x4000) ? intreq & intena & 0x3fff : 0;
    for (i = 0; i < 14; i++)
        if (pending & (1 << i) && level[i] > l) l = level[i];
    m68k_set_irq(l);
    m68k_end_timeslice();
}

static void raise_int(int bits)
{
    intreq |= bits;
    update_irq();
}

static void setclr(uint16_t *reg, uint16_t v)
{
    if (v & 0x8000) *reg |= v & 0x7fff;
    else *reg &= ~v;
}

/* ---- Custom chips and CIAs ---- */

static uint32_t custom_read(uint32_t reg)
{
    switch (reg) {
    case 0x002: return dmacon;
    case 0x00c: return joy1dat;
    case 0x018: return 0x3000;   /* serial output idle, nothing received */
    case 0x01c: return intena;
    case 0x01e: return intreq;
    case 0x088: return 0;
    }
    unmapped++;
    return 0;
}

static void custom_write(uint32_t reg, uint16_t v)
{
    uint16_t old;
    int      i;

    if (reg >= 0xa0 && reg < 0xe0) {
        i = (reg - 0xa0) >> 4;
        if ((reg & 15) >= 4 && (reg & 15) < 10) aud_regs[i][(reg & 15) / 2 - 2] = v;
        return;
    }
    switch (reg) {
    case 0x096:
        old = dmacon;
        setclr(&dmacon, v);
        for (i = 0; i < 4; i++)
            if (dmacon & ~old & (1 << i)) {
                aud[i].left = 1;     /* the first interrupt comes at once */
            }
        break;
    case 0x09a: setclr(&intena, v); update_irq(); break;
    case 0x09c: setclr(&intreq, v); update_irq(); break;
    }
}

static uint32_t cia_read(int b, int reg)
{
    uint8_t v;

    switch (reg) {
    case 0x0: return b ? 0xff : fire ? 0x7f : 0xff;
    case 0xc: return sdr;
    case 0xd:
        v = b ? icr_b : icr_a;
        if (b) icr_b = 0; else icr_a = 0;
        return v;
    }
    return 0;
}

static void cia_write(int b, int reg, uint8_t v)
{
    if (reg == 6) latch_lo[b] = v;
    if (reg == 7) {              /* one-shot mode: writing the high byte starts it */
        latch_hi[b] = v;
        timer[b] = (latch_hi[b] << 8 | latch_lo[b]) * 10 + 1;
    }
}

static void tick(int cycles)
{
    int i, n;

    for (i = 0; i < 2; i++)
        if (timer[i] > 0 && (timer[i] -= cycles) <= 0) {
            timer[i] = 0;
            if (i) icr_b |= 0x82; else icr_a |= 0x82;
            update_irq();
        }
    for (i = 0; i < 4; i++) {
        if (!(dmacon & (1 << i)) || !(dmacon & 0x200)) continue;
        aud[i].left -= cycles;
        if (aud[i].left <= 0) {
            n = aud_regs[i][0] * 2 * aud_regs[i][1] * 2;
            aud[i].left += n > SLICE ? n : SLICE;
            raise_int(0x80 << i);
        }
    }
}

/* ---- Memory ---- */

static void note(uint32_t a, int n, int how)
{
    int i;

    a -= game_base;
    if (a >= GAME_SIZE) return;
    for (i = 0; i < n && a + i < GAME_SIZE; i++) access_map[a + i] |= i ? how | A_LOW : how;
    if (how >= A_WRITE8 && a < GAME_SIZE) written[a / BLOCK] = written[(a + n - 1) / BLOCK] = 1;
}

unsigned int m68k_read_memory_8(unsigned int a)
{
    uint32_t v;

    a &= 0xffffff;
    if (a < MEM_SIZE) { note(a, 1, A_READ8); return mem[a]; }
    if ((a & 0xfff000) == 0xdff000) {
        v = custom_read(a & 0xffe);
        return a & 1 ? v & 0xff : v >> 8;
    }
    if ((a & 0xfff000) == 0xbfe000) return cia_read(0, a >> 8 & 15);
    if ((a & 0xfff000) == 0xbfd000) return cia_read(1, a >> 8 & 15);
    unmapped++;
    return 0;
}

unsigned int m68k_read_memory_16(unsigned int a)
{
    a &= 0xffffff;
    if (a < MEM_SIZE - 1) { note(a, 2, A_READ16); return mem[a] << 8 | mem[a + 1]; }
    if ((a & 0xfff000) == 0xdff000) return custom_read(a & 0xffe);
    unmapped++;
    return 0;
}

unsigned int m68k_read_memory_32(unsigned int a)
{
    a &= 0xffffff;
    if (a < MEM_SIZE - 3) { note(a, 4, A_READ32); return be32(mem + a); }
    return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2);
}

void m68k_write_memory_8(unsigned int a, unsigned int v)
{
    a &= 0xffffff;
    if (a < MEM_SIZE) { note(a, 1, A_WRITE8); mem[a] = v; return; }
    if ((a & 0xfff000) == 0xbfe000) { cia_write(0, a >> 8 & 15, v); return; }
    if ((a & 0xfff000) == 0xbfd000) { cia_write(1, a >> 8 & 15, v); return; }
    unmapped++;
}

void m68k_write_memory_16(unsigned int a, unsigned int v)
{
    a &= 0xffffff;
    if (a < MEM_SIZE - 1) { note(a, 2, A_WRITE16); mem[a] = v >> 8; mem[a + 1] = v; return; }
    if ((a & 0xfff000) == 0xdff000) { custom_write(a & 0xffe, v); return; }
    unmapped++;
}

void m68k_write_memory_32(unsigned int a, unsigned int v)
{
    a &= 0xffffff;
    if (a < MEM_SIZE - 3) { note(a, 4, A_WRITE32); put32(a, v); return; }
    m68k_write_memory_16(a, v >> 16);
    m68k_write_memory_16(a + 2, v & 0xffff);
}

unsigned int m68k_read_disassembler_16(unsigned int a) { return m68k_read_memory_16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return m68k_read_memory_32(a); }

/* ---- Loading ---- */

static uint32_t next(const uint8_t **p, const uint8_t *end)
{
    uint32_t v;

    if (end - *p < 4) die("truncated executable");
    v = be32(*p);
    *p += 4;
    return v;
}

static void load_program(const uint8_t *slave, long size)
{
    const uint8_t *p, *end;
    uint32_t       n, i, h, type, chip, fast, v, k, target, bytes[MAX_HUNKS];

    end = slave + size;
    for (p = slave + 4; p + 4 <= end && be32(p) != 0x3f3; p += 2) ;
    next(&p, end);
    if (next(&p, end) != 0) die("unexpected executable header");
    n = next(&p, end);
    if (n > MAX_HUNKS) die("too many hunks");
    next(&p, end);
    next(&p, end);
    chip = CHIP_BASE;
    fast = FAST_BASE;
    for (i = 0; i < n; i++) {
        v = next(&p, end);
        bytes[i] = (v & 0x3fffffff) * 4;
        hunk_base[i] = v >> 30 == 1 ? chip : fast;
        if (v >> 30 == 1) chip += bytes[i]; else fast += bytes[i];
        if (chip > FAST_BASE || fast > MEM_SIZE - 0x4000) die("program too big");
    }
    for (h = 0; h < n;) {
        type = next(&p, end) & 0x3fffffff;
        switch (type) {
        case 0x3e9:
        case 0x3ea:
            v = next(&p, end) * 4;
            if (v > bytes[h] || v > (uint32_t) (end - p)) die("bad hunk size");
            memcpy(mem + hunk_base[h], p, v);
            p += v;
            break;
        case 0x3eb: next(&p, end); break;
        case 0x3ec:
            while ((k = next(&p, end)) != 0) {
                target = next(&p, end);
                if (target >= n) die("bad relocation");
                while (k--) {
                    v = next(&p, end);
                    if (v + 4 > bytes[h]) die("bad relocation");
                    v += hunk_base[h];
                    put32(v, be32(mem + v) + hunk_base[target]);
                }
            }
            break;
        case 0x3f2: h++; break;
        default: die("unknown hunk type");
        }
    }
    for (i = 0; i < n; i++) printf("hunk %u at %06x, %u bytes\n", i, hunk_base[i], bytes[i]);
}

/* ---- Screen ---- */

static void png_chunk(FILE *f, const char *type, const uint8_t *p, uint32_t n)
{
    uint8_t  b[4];
    uint32_t crc;

    b[0] = n >> 24; b[1] = n >> 16; b[2] = n >> 8; b[3] = n;
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    fwrite(p, 1, n, f);
    crc = crc32(crc32(0, (const Bytef *) type, 4), p, n);
    b[0] = crc >> 24; b[1] = crc >> 16; b[2] = crc >> 8; b[3] = crc;
    fwrite(b, 1, 4, f);
}

static void shot(const char *dir, const char *name)
{
    static uint8_t rgb[200 * (1 + 320 * 3)], z[400000];
    static uint8_t idx[200][320];
    uint8_t        head[13] = { 0, 0, 1, 64, 0, 0, 0, 200, 8, 2, 0, 0, 0 };
    uint32_t       copper, a, ptr[0x40], spr, p0, p1, w;
    uint16_t       reg, val, col[32];
    uint8_t       *o;
    char           path[1024];
    int            x, y, i, c, top, bot, sx;
    uLongf         n;
    FILE          *f;

    memset(ptr, 0, sizeof(ptr));
    memset(col, 0, sizeof(col));
    copper = hunk_base[3] + 4;
    for (a = copper; be32(mem + a) != 0xfffffffe && a < copper + 0x200; a += 4) {
        reg = mem[a] << 8 | mem[a + 1];
        val = mem[a + 2] << 8 | mem[a + 3];
        if (reg >= 0x180 && reg < 0x1c0) col[(reg - 0x180) / 2] = val;
        if (reg >= 0xe0 && reg < 0x140)
            ptr[(reg - 0xe0) / 4] = reg & 2 ? (ptr[(reg - 0xe0) / 4] & 0xffff0000) | val
                                            : (ptr[(reg - 0xe0) / 4] & 0xffff) | (uint32_t) val << 16;
    }
    for (y = 0; y < 200; y++)
        for (x = 0; x < 320; x++) {
            c = 0;
            for (i = 0; i < 4; i++)
                c |= (mem[(ptr[i] + y * 40 + x / 8) % MEM_SIZE] >> (7 - x % 8) & 1) << i;
            idx[y][x] = c;
        }
    for (i = 7; i >= 0; i--) {       /* sprite 0 is in front */
        spr = ptr[16 + i] % (MEM_SIZE - 0x1000);
        w = be32(mem + spr);
        top = (w >> 24) | (w & 4) << 6;
        bot = (w >> 8 & 0xff) | (w & 2) << 7;
        sx = ((w >> 16 & 0xff) << 1 | (w & 1)) - 0x81;
        for (y = top; y < bot && w != 0; y++) {
            p0 = be32(mem + spr + 4 + (y - top) * 4);
            p1 = p0 & 0xffff;
            p0 >>= 16;
            for (x = 0; x < 16; x++) {
                c = (p0 >> (15 - x) & 1) | (p1 >> (15 - x) & 1) << 1;
                if (c && y - 0x3c >= 0 && y - 0x3c < 200 && sx + x >= 0 && sx + x < 320)
                    idx[y - 0x3c][sx + x] = 16 + (i / 2) * 4 + c;
            }
        }
    }
    o = rgb;
    for (y = 0; y < 200; y++) {
        *o++ = 0;
        for (x = 0; x < 320; x++) {
            val = col[idx[y][x]];
            *o++ = (val >> 8 & 15) * 17;
            *o++ = (val >> 4 & 15) * 17;
            *o++ = (val & 15) * 17;
        }
    }
    n = sizeof(z);
    compress(z, &n, rgb, sizeof(rgb));
    snprintf(path, sizeof(path), "%s/%s.png", dir, name);
    f = fopen(path, "wb");
    if (f == NULL) { perror(path); exit(1); }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    png_chunk(f, "IHDR", head, 13);
    png_chunk(f, "IDAT", z, n);
    png_chunk(f, "IEND", z, 0);
    fclose(f);
}

/* ---- Running ---- */

static void run_frame(void)
{
    int left, done;

    raise_int(INT_VERTB);
    /* Devices run on Amiga time, the CPU at `speed` times that. */
    for (left = FRAME_CYCLES; left > 0; left -= SLICE) {
        done = 0;
        while (done < SLICE * speed) done += m68k_execute(SLICE * speed - done);
        tick(SLICE);
    }
}

static void key(int code)
{
    code ^= 0xff;
    sdr = code << 1 | (code >> 7 & 1);
    icr_a |= 0x88;
    update_irq();
}

static void start(const char *slave_path, const char *game_path)
{
    static const uint8_t stub[4] = { 0x70, 0x00, 0x4e, 0x75 };
    uint8_t *slave, *game;
    long     size, game_size;

    slave = load(slave_path, &size);
    game = load(game_path, &game_size);
    if (game_size < GAME_SIZE) /* the title can follow */
        die("game data has the wrong size");
    load_program(slave, size);
    game_base = hunk_base[1] + 4;
    memcpy(mem + game_base, game, GAME_SIZE);
    memcpy(mem + STUB, stub, 4);
    put32(game_base + GAME_SIZE, STUB);          /* saveLapRecords */
    put32(game_base + GAME_SIZE + 4, STUB);      /* readWriteSaveSlotData */
    put32(0, MEM_SIZE - 16);
    put32(4, hunk_base[0]);
    dmacon = 0x200;

    m68k_init();
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    m68k_pulse_reset();
    m68k_set_reg(M68K_REG_SR, 0x2000);
}

static int run_script(const char *path, const char *dir)
{
    char *script, *line, *save_ptr, op[16], arg[200];
    long  size;
    int   n, frame, u, d, l, r;

    script = load(path, &size);
    frame = 0;
    for (line = strtok_r(script, "\n", &save_ptr); line; line = strtok_r(NULL, "\n", &save_ptr)) {
        arg[0] = 0;
        if (line[0] == '#' || sscanf(line, "%15s %199s", op, arg) < 1) continue;
        if (!strcmp(op, "speed")) speed = atoi(arg) > 0 ? atoi(arg) : 1;
        else if (!strcmp(op, "wait")) for (n = atoi(arg); n > 0; n--, frame++) run_frame();
        else if (!strcmp(op, "down")) key(strtol(arg, NULL, 16) & 0x7f);
        else if (!strcmp(op, "up")) key(strtol(arg, NULL, 16) | 0x80);
        else if (!strcmp(op, "joy")) {
            u = strchr(arg, 'u') != NULL; d = strchr(arg, 'd') != NULL;
            l = strchr(arg, 'l') != NULL; r = strchr(arg, 'r') != NULL;
            fire = strchr(arg, 'f') != NULL;
            joy1dat = l << 9 | (l ^ u) << 8 | r << 1 | (r ^ d);
        }
        else if (!strcmp(op, "shot")) shot(dir, arg);
        else if (!strcmp(op, "mem")) save(dir, arg, ".mem", mem, MEM_SIZE);
        else die("unknown script command");
    }
    free(script);
    return frame;
}

#ifndef REF_LIBRARY
int main(int argc, char **argv)
{
    int frame;

    if (argc != 5) { fprintf(stderr, "usage: ref SLAVE GAMEDATA SCRIPT OUTDIR\n"); return 2; }
    start(argv[1], argv[2]);
    frame = run_script(argv[3], argv[4]);
    save(argv[4], "access", ".bin", access_map, GAME_SIZE);
    printf("%d frames, pc %06x, unmapped accesses %d\n", frame,
           m68k_get_reg(NULL, M68K_REG_PC), unmapped);
    return 0;
}
#endif
