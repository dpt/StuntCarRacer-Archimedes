/* Copy the simulation's state to and from the original's memory. */
#include "../src/state.h"

/* The game that the tests use now; there are two, which take turns. */
static game_state games[2], *g = games;

static const struct { const char *name; uint32_t offset, bytes; } fields[] = {
#define SIZE_B 1
#define SIZE_W 2
#define SIZE_U 2
#define SIZE_L 4
#define FIELD(kind, name, offset, count) { #name, offset, (count) * SIZE_##kind },
    STATE(FIELD)
};

static int get(const uint8_t *p, int size, int is_signed)
{
    if (size == 1) return p[0];
    if (size == 4) return (int) be32(p);
    return is_signed ? (int16_t) (p[0] << 8 | p[1]) : p[0] << 8 | p[1];
}

static void put(uint8_t *p, int size, int v)
{
    for (; size > 0; size--) *p++ = v >> 8 * (size - 1);
}

static void load_state(const uint8_t *data)
{
    int i;

#define LOAD(kind, name, offset, count) \
    for (i = 0; i < count; i++) \
        ((int *) &g->name)[i] = get(data + offset + i * SIZE_##kind, SIZE_##kind, *#kind == 'W');
    STATE(LOAD)
    g->random.high = be32(data + 0x53ea2);
    g->random.low = data[0x53ea6];
    memcpy(g->drawbridge, data + DRAWBRIDGE_HEIGHTS, sizeof(g->drawbridge));
}

static void store_state(uint8_t *data)
{
    int i;

#define STORE(kind, name, offset, count) \
    for (i = 0; i < count; i++) \
        put(data + offset + i * SIZE_##kind, SIZE_##kind, ((int *) &g->name)[i]);
    STATE(STORE)
    put(data + 0x53ea2, 4, g->random.high);
    data[0x53ea6] = g->random.low;
    memcpy(data + DRAWBRIDGE_HEIGHTS, g->drawbridge, sizeof(g->drawbridge));
}

/* A variable that its type in the original could not hold, or NULL. */
static const char *out_of_range(void)
{
    uint8_t bytes[4];
    int     i, v;

#define CHECK(kind, name, offset, count) \
    for (i = 0; i < count; i++) { \
        v = ((int *) &g->name)[i]; \
        put(bytes, SIZE_##kind, v); \
        if (get(bytes, SIZE_##kind, *#kind == 'W') != v) return #name; \
    }
    STATE(CHECK)
    return NULL;
}

/* Compare two copies of the game's memory; returns 1 if they differ. */
static int report(const uint8_t *got, const uint8_t *want, int call, int show)
{
    const char *name;
    uint32_t    a, i;

    if (!memcmp(got, want, GAME_SIZE)) return 0;
    for (a = 0; a < GAME_SIZE && show; a++) {
        if (got[a] == want[a]) continue;
        name = "not in STATE";
        for (i = 0; i < sizeof(fields) / sizeof(*fields); i++)
            if (a - fields[i].offset < fields[i].bytes) name = fields[i].name;
        printf("call %d: %05x %s: got %02x, want %02x\n", call, a, name, got[a], want[a]);
    }
    return 1;
}
