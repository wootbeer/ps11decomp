/* Test rig: runs the original ROM in SameBoy, headless and deterministic.
 *
 *   rig play ROM BOOT SCRIPT [-t TRACE] [-s PREFIX]   play an input script
 *   rig explore ROM BOOT TRACE SECONDS SEED [PREFIX]  look for new code with random input
 *
 * A script has a line for each step: "FRAMES KEYS [shot]", KEYS being any of UDLRABSs
 * (S is Start, s Select) or "-" for none; "shot" saves a picture after the step.
 *
 * "patch BANK:ADDRESS VALUE" changes a byte of the ROM,
 * "poke ADDRESS VALUE" (hex) writes a byte of RAM once, "hold ADDRESS VALUE" before every
 * frame from there on.
 *
 * "-c COVERED" with either compares the C of game/ with the original as it plays (see check.c), and
 * marks in COVERED, laid out as a trace, the code of the original that was compared.
 *
 *   rig whole ROM BOOT SCRIPT [-c COVERED]
 *                                plays with the whole game in C in step with it (see whole.c)
 *
 *   rig fuzz ROM BOOT SCRIPT CALLS SEED -c COVERED    plays the script, then compares made-up scenes
 *
 * A trace is one byte for each ROM byte: bit 0 an instruction starts here, bit 1 another
 * byte of an instruction, bit 2 read as data. An existing trace is added to.
 */
#include "check.h"
#include <Core/gb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ROM_MAX (8 << 20)
enum { T_OP = 1, T_ARG = 2, T_DATA = 4 };

GB_gameboy_t *gb;
static uint8_t trace[ROM_MAX];
static uint8_t covered[ROM_MAX];
static const char *covered_name;
static size_t rom_size;
uint32_t pixels[160 * 144];
static unsigned found; /* instructions seen for the first time */
static int in_fetch;   /* bytes of the current instruction still to be read */
static uint16_t fetch_pc;
static bool vblank;

static const uint8_t op_len[256] = {
    1,3,1,1,1,1,2,1,3,1,1,1,1,1,2,1, 2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1,
    2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1, 2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,3,3,3,1,2,1,1,1,3,2,3,3,2,1, 1,1,3,1,3,1,2,1,1,1,3,1,3,1,2,1,
    2,1,1,1,1,1,2,1,2,1,3,1,1,1,2,1, 2,1,1,1,1,1,2,1,2,1,3,1,1,1,2,1,
};

static size_t rom_offset(uint16_t a)
{
    uint16_t bank = 0;
    if (a >= 0x8000) return SIZE_MAX;
    if (a < 0x4000) return a;
    GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, &bank);
    size_t o = (size_t)bank * 0x4000 + a - 0x4000;
    return o < rom_size ? o : SIZE_MAX;
}

static void on_exec(GB_gameboy_t *g, uint16_t a, uint8_t op)
{
    (void)g;
    if (whole_on) whole_exec(a, covered);
    else if (covered_name) check_exec(a, op);
    size_t o = rom_offset(a);
    in_fetch = op_len[op] - 1;
    fetch_pc = a;
    if (o == SIZE_MAX) return;
    if (!(trace[o] & T_OP)) found++;
    trace[o] |= T_OP;
    for (int i = 1; i < op_len[op]; i++)
        if (o + i < rom_size) trace[o + i] |= T_ARG;
}

static uint8_t on_read(GB_gameboy_t *g, uint16_t a, uint8_t v)
{
    if (whole_on) whole_log_read(a, v);
    else if (covered_name) check_read(a, v);
    if (a >= 0x8000) return v;
    if (a == (uint16_t)g->pc || a == (uint16_t)(g->pc - 1)) return v; /* a fetch */
    if (a > fetch_pc && a <= fetch_pc + 2) return v;
    size_t o = rom_offset(a);
    if (o != SIZE_MAX) trace[o] |= T_DATA;
    return v;
}

static bool on_write(GB_gameboy_t *g, uint16_t a, uint8_t v)
{
    (void)g;
    check_write(a, v);
    return true;
}

static uint32_t on_rgb(GB_gameboy_t *g, uint8_t r, uint8_t gr, uint8_t b)
{
    (void)g;
    return r << 16 | gr << 8 | b;
}

static void on_vblank(GB_gameboy_t *g, GB_vblank_type_t t) { (void)g; (void)t; vblank = true; }
static void on_log(GB_gameboy_t *g, const char *s, GB_log_attributes_t a) { (void)g; (void)s; (void)a; }

static void start(const char *rom, const char *boot)
{
    gb = GB_init(GB_alloc(), GB_MODEL_CGB_E);
    GB_set_log_callback(gb, on_log);
    GB_random_set_enabled(false);
    GB_set_turbo_mode(gb, true, true);
    GB_set_pixels_output(gb, pixels);
    GB_set_rgb_encode_callback(gb, on_rgb);
    GB_set_vblank_callback(gb, on_vblank);
    GB_set_color_correction_mode(gb, GB_COLOR_CORRECTION_DISABLED);
    if (GB_load_boot_rom(gb, boot) || GB_load_rom(gb, rom)) {
        fprintf(stderr, "can't read the ROM or the boot ROM\n");
        exit(1);
    }
    GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, &rom_size, NULL);
    GB_reset(gb);
    if (whole_on) whole_start();
    while (!gb->boot_rom_finished) GB_run(gb);
    GB_set_execution_callback(gb, on_exec);
    GB_set_read_memory_callback(gb, on_read);
    if (covered_name && !whole_on) {
        GB_set_write_memory_callback(gb, on_write);
        check_start(covered);
    }
}

static void frame(unsigned keys)
{
    GB_set_key_mask(gb, keys);
    vblank = false;
    while (!vblank) GB_run(gb);
}

static struct { uint16_t a; uint8_t v; } holds[32];
static int hold_count;

static void shot(const char *prefix, int n)
{
    char name[512];
    snprintf(name, sizeof name, "%s%04d.ppm", prefix, n);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6 160 144 255\n");
    for (int i = 0; i < 160 * 144; i++) {
        fputc(pixels[i] >> 16, f); fputc(pixels[i] >> 8, f); fputc(pixels[i], f);
    }
    fclose(f);
}

static void load_bytes(const char *n, uint8_t *to)
{
    FILE *f = fopen(n, "rb");
    if (f) { if (!fread(to, 1, rom_size, f)) {} fclose(f); }
}

static void save_bytes(const char *n, const uint8_t *from)
{
    FILE *f = fopen(n, "wb");
    if (!f || fwrite(from, 1, rom_size, f) != rom_size) { perror(n); exit(1); }
    fclose(f);
}

static unsigned parse_keys(const char *s)
{
    static const char names[] = "RLUDABsS";
    unsigned k = 0;
    for (; *s; s++) {
        const char *p = strchr(names, *s);
        if (p) k |= 1u << (p - names);
    }
    return k;
}

static void poke(uint16_t a, uint8_t v) { whole_on ? whole_poke(a, v) : check_poke(a, v); }

static int play(int argc, char **argv)
{
    const char *trace_name = NULL, *prefix = "shot";
    for (int i = 5; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "-t")) trace_name = argv[i + 1];
        if (!strcmp(argv[i], "-s")) prefix = argv[i + 1];
    }
    if (trace_name) load_bytes(trace_name, trace);
    FILE *f = fopen(argv[4], "r");
    if (!f) { perror(argv[4]); return 1; }
    char line[256], keys[32], extra[32];
    int frames, total = 0;
    while (fgets(line, sizeof line, f)) {
        extra[0] = 0;
        unsigned b, a, v;
        if (sscanf(line, "poke %x %x", &a, &v) == 2) { poke(a, v); continue; }
        if (sscanf(line, "patch %x:%x %x", &b, &a, &v) == 3) { check_patch(b, a, v); continue; }
        if (sscanf(line, "hold %x %x", &a, &v) == 2 && hold_count < 32) {
            holds[hold_count].a = a; holds[hold_count++].v = v;
            continue;
        }
        if (line[0] == '#' || sscanf(line, "%d %31s %31s", &frames, keys, extra) < 2) continue;
        for (int i = 0; i < frames; i++, total++) {
            for (int h = 0; h < hold_count; h++) poke(holds[h].a, holds[h].v);
            frame(parse_keys(keys));
        }
        if (!strcmp(extra, "shot")) shot(prefix, total);
    }
    fclose(f);
    if (trace_name) save_bytes(trace_name, trace);
    printf("%d frames\n", total);
    return 0;
}

static unsigned rnd_state = 1;
static unsigned rnd(unsigned n)
{
    rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5;
    return rnd_state % n;
}

#define POOL 4096
static int explore(int argc, char **argv)
{
    const char *trace_name = argv[4];
    int seconds = atoi(argv[5]);
    rnd_state = strtoul(argv[6], NULL, 0) * 2654435761u | 1;
    load_bytes(trace_name, trace);
    size_t size = GB_get_save_state_size(gb);
    static uint8_t *pool[POOL];
    static unsigned picks[POOL];
    int n = 0;
    time_t end = time(NULL) + seconds;
    pool[n] = malloc(size); GB_save_state_to_buffer(gb, pool[n++]);
    unsigned long total = 0;
    while (time(NULL) < end) {
        /* the newer states and the less used ones more often */
        int p = rnd(3) ? n - 1 - (int)rnd(n < 24 ? n : 24) : (int)rnd(n);
        int q = rnd(n);
        if (picks[q] < picks[p]) p = q;
        picks[p]++;
        GB_load_state_from_buffer(gb, pool[p], size);
        int left = 200 + rnd(1800);
        unsigned style = rnd(4);
        found = 0;
        while (left > 0) {
            unsigned keys = 0;
            unsigned d = rnd(9);
            if (d < 8) keys = (unsigned[]){1, 2, 4, 8, 5, 6, 9, 10}[d];
            if (style != 3) keys |= rnd(3) ? 0x10 : 0;
            if (!rnd(4)) keys |= 0x20;
            if (!rnd(style == 0 ? 6 : 40)) keys = 0x80;
            if (!rnd(40)) keys = 0x40;
            int hold = 2 + rnd(30);
            for (int i = 0; i < hold; i++, left--, total++)
                frame(style == 1 && (i & 4) ? keys & ~0x10u : keys);
        }
        if (found >= 4 && n < POOL) {
            pool[n] = malloc(size); GB_save_state_to_buffer(gb, pool[n]);
            if (argc > 7) shot(argv[7], n);
            n++;
        } else if (n < 64 && !rnd(10)) {
            pool[n] = malloc(size); GB_save_state_to_buffer(gb, pool[n++]);
        }
    }
    unsigned ops = 0;
    for (size_t i = 0; i < rom_size; i++) ops += trace[i] & T_OP;
    printf("%lu frames, %d states, %u instructions seen\n", total, n, ops);
    save_bytes(trace_name, trace);
    return 0;
}

static int run(int argc, char **argv)
{
    if (argc >= 5 && !strcmp(argv[1], "play")) return play(argc, argv);
    if (argc >= 5 && !strcmp(argv[1], "whole")) return play(argc, argv) || !whole_report();
    if (argc >= 7 && !strcmp(argv[1], "explore")) return explore(argc, argv);
    if (argc >= 7 && !strcmp(argv[1], "fuzz") && covered_name)
        return play(5, argv) || check_fuzz(strtoul(argv[5], NULL, 0), strtoul(argv[6], NULL, 0));
    fprintf(stderr, "usage: rig play ROM BOOT SCRIPT [-t TRACE] [-s PREFIX] [-c COVERED]\n"
                    "       rig explore ROM BOOT TRACE SECONDS SEED [PREFIX] [-c COVERED]\n"
                    "       rig fuzz ROM BOOT SCRIPT CALLS SEED -c COVERED\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc >= 7 && !strcmp(argv[argc - 2], "-c")) {
        covered_name = argv[argc - 1];
        argc -= 2;
    }
    whole_on = argc >= 5 && !strcmp(argv[1], "whole");
    if (argc >= 5) start(argv[2], argv[3]);
    if (covered_name) load_bytes(covered_name, covered);
    int result = run(argc, argv);
    if (covered_name) {
        save_bytes(covered_name, covered);
        if (strcmp(argv[1], "fuzz") && !whole_on && !check_report()) result = 1;
    }
    return result;
}
