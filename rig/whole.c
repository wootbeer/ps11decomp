/* Runs the whole game in C in step with the original.
 *
 * The C starts from the original's memory at Main and then runs on its own. Each time the original
 * waits for the next frame, so does the C; there all of memory must be the same, and then the
 * picture the C's display code (port/hw.c) draws is compared with the emulator's. The C only gets
 * the buttons, the timer and the count of frames from the original: that one also counts the frames
 * in which the original was too slow.
 */
#include "check.h"
#include "../game/level.h"
#include "../port/hw.h"
#include <Core/gb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

extern GB_gameboy_t *gb;
extern uint32_t pixels[160 * 144];

bool whole_on;
static ucontext_t rig_side, c_side;
static bool running, over, asleep;
static uint8_t *ram, *vram, *hram;
static uint16_t picture[SCREEN_H][SCREEN_W];
static unsigned long frames, late, bad_frames, bad_pictures, bad_pixels, starts;
static uint8_t frame_before;

/* What the original read since its last wait. */
enum { LOG = 4096 };
static struct { uint8_t value[LOG]; unsigned count, at; } joyp, div_;
static bool read_failed;

uint8_t whole_read(uint8_t reg)
{
    if (reg != IO_JOYP && reg != IO_DIV) return HwRead(reg);
    unsigned *at = reg == IO_JOYP ? &joyp.at : &div_.at;
    if (*at >= (reg == IO_JOYP ? joyp.count : div_.count)) { read_failed = true; return 0xff; }
    return (reg == IO_JOYP ? joyp.value : div_.value)[(*at)++];
}

void whole_log_read(uint16_t a, uint8_t v)
{
    if (a == 0xff00 && joyp.count < LOG) joyp.value[joyp.count++] = v;
    if (a == 0xff04 && div_.count < LOG) div_.value[div_.count++] = v;
}

void whole_wait(void)
{
    swapcontext(&c_side, &rig_side);
    memcpy(mem.oam, wOamA, sizeof mem.oam);
    hFrame = hram[0x11];
}

void whole_restart(void)
{
    over = true;
    for (;;) swapcontext(&c_side, &rig_side);
}

static void run_c(void) { swapcontext(&rig_side, &c_side); }

static void start_c(void)
{
    static char stack[1 << 20];
    size_t size;
    mem.rom = GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, &size, NULL);
    memcpy(mem.wram, ram, sizeof mem.wram);
    memcpy(mem.vram, vram, sizeof mem.vram);
    memcpy(mem.hram, hram, sizeof mem.hram);
    HwReset();
    getcontext(&c_side);
    c_side.uc_stack.ss_sp = stack;
    c_side.uc_stack.ss_size = sizeof stack;
    makecontext(&c_side, Main, 0);
    running = true;
    over = false;
    starts++;
}

static bool ignored(unsigned bank, unsigned a)
{
    if (a >= 0xff80) /* the DMA routine, banks, jumps, bytes that pass parameters, what the interrupts change */
        return a <= 0xff90 || (a >= 0xff93 && a <= 0xff96) || (a >= 0xff9b && a <= 0xffa3) || (a >= 0xffa6 && a <= 0xffaa) || a == 0xffba;
    return !bank && ((a >= 0xc140 && a < 0xc1a0) || a == 0xc1fc || a == 0xc1fd);
}

static unsigned compare(const char *what, unsigned bank, unsigned base, const uint8_t *c, const uint8_t *o, unsigned n, bool print)
{
    unsigned bad = 0;
    if (!memcmp(c, o, n)) return 0;
    for (unsigned i = 0; i < n; i++) {
        if (c[i] == o[i] || ignored(bank, base + i)) continue;
        if (print && bad < 8) printf("    %s%u:%04x: the C %02x, the original %02x\n", what, bank, base + i, c[i], o[i]);
        bad++;
    }
    return bad;
}

static unsigned compare_all(bool print)
{
    unsigned bad = compare("", 0, 0xff80, mem.hram, hram, 0x7f, print);
    for (int i = 0; i < 8; i++) bad += compare("ram ", i, i ? 0xd000 : 0xc000, mem.wram[i], ram + i * 0x1000, 0x1000, print);
    for (int i = 0; i < 2; i++) bad += compare("vram ", i, 0x8000, mem.vram[i], vram + i * 0x2000, 0x2000, print);
    return bad;
}

/* With PS11_SOUND=NAME: both sounds, 48000 samples a second, as floats in NAME.c and NAME.original. */
static FILE *sound_c, *sound_original;

static void on_sample(GB_gameboy_t *g, GB_sample_t *s)
{
    (void)g;
    float v[2] = {s->left / 32768.0f, s->right / 32768.0f};
    if (running) fwrite(v, sizeof v, 1, sound_original);
}

void whole_start(void)
{
    if (getenv("PS11_SOUND")) {
        char name[256];
        snprintf(name, sizeof name, "%s.c", getenv("PS11_SOUND"));
        sound_c = fopen(name, "wb");
        snprintf(name, sizeof name, "%s.original", getenv("PS11_SOUND"));
        sound_original = fopen(name, "wb");
        if (!sound_c || !sound_original) exit(1);
        GB_set_sample_rate(gb, 48000);
        GB_set_highpass_filter_mode(gb, GB_HIGHPASS_ACCURATE);
        GB_apu_set_sample_callback(gb, on_sample);
    }
}

static void record_sound(void)
{
    static float samples[804 * 2];
    static double part;
    part += 48000 / FRAMES_A_SECOND;
    int n = (int)part;
    part -= n;
    HwSound(samples, n);
    fwrite(samples, 8, n, sound_c);
}

static void frame_starts(void)
{
    if (!running) return;
    read_failed = false;
    run_c();
    if (over) {
        printf("frame %lu: the C started over, the original didn't\n", frames);
        exit(1);
    }
    frames++;
    if (compare_all(false) || read_failed) {
        if (bad_frames++ < 3) {
            printf("DIFFERENT at frame %lu%s\n", frames, read_failed ? "; read what the original didn't" : "");
            compare_all(true);
        }
        if (bad_frames == 30) { printf("too different to go on\n"); exit(1); }
    }
    if (getenv("PS11_SOUND")) record_sound();
    HwDrawFrame(picture);
    frame_before = hram[0x11];
    joyp.count = joyp.at = div_.count = div_.at = 0;
    asleep = true;
}

static void save_pictures(unsigned bad)
{
    char name[64];
    static int saved;
    if (saved >= 40) return;
    for (int which = 0; which < 2; which++) {
        snprintf(name, sizeof name, "build/diff%02d%s.ppm", saved, which ? "_original" : "_c");
        FILE *f = fopen(name, "wb");
        if (!f) return;
        fprintf(f, "P6 160 144 255\n");
        for (int i = 0; i < 160 * 144; i++) {
            uint16_t c = picture[i / 160][i % 160];
            uint32_t p = which ? pixels[i] : (uint32_t)((c & 31) << 19 | (c >> 5 & 31) << 11 | (c >> 10 & 31) << 3);
            fputc(p >> 16, f); fputc(p >> 8, f); fputc(p, f);
        }
        fclose(f);
    }
    printf("frame %lu: %u pixels different: build/diff%02d\n", frames, bad, saved++);
}

static void frame_ends(void)
{
    if (!running || !asleep) return;
    asleep = false;
    if ((uint8_t)(hram[0x11] - frame_before) != 1) { late++; return; }
    if (!(HwRead(IO_LCDC) & 0x80)) return;
    unsigned bad = 0;
    for (int i = 0; i < 160 * 144; i++) {
        uint16_t c = picture[i / 160][i % 160];
        uint32_t p = pixels[i];
        bad += (c & 31) != (p >> 19 & 31) || (c >> 5 & 31) != (p >> 11 & 31) || (c >> 10 & 31) != (p >> 3 & 31);
    }
    if (!bad) return;
    bad_pictures++;
    bad_pixels += bad;
    if (getenv("PS11_DIFFS") && frames % atoi(getenv("PS11_DIFFS")) == 0) save_pictures(bad);
}

void whole_exec(uint16_t addr, uint8_t *covered)
{
    uint16_t bank = 0;
    size_t size;
    if (addr >= 0x8000) return;
    if (addr >= 0x4000) GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, &bank);
    if (running) covered[(bank & 0x1f) * 0x4000 + (addr & 0x3fff)] = 1;
    if (!ram) {
        ram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, &size, NULL);
        vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, &size, NULL);
        hram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_HRAM, &size, NULL);
    }
    if (addr == 0x1456) { frame_starts(); return; }
    if (addr == 0x1460) { frame_ends(); return; }
    if (addr != 0x4040 && addr != 0x53f8 && addr != 0x5433 && addr != 0x5400 && addr != 0x543b) return;
    if (addr == 0x4040 && bank == 1) {
        if (running) {
            run_c();
            if (!over) { printf("the original started over, the C didn't\n"); exit(1); }
        }
        joyp.count = joyp.at = div_.count = div_.at = 0;
        start_c();
    } else if (bank == 0x0e) {
        if (addr == 0x53f8 || addr == 0x5433) frame_starts();
        else frame_ends();
    }
}

void whole_poke(uint16_t addr, uint8_t value)
{
    GB_write_memory(gb, addr, value);
    if (addr < 0xd000) mem.wram[0][addr - 0xc000] = value;
    else mem.wram[1][addr - 0xd000] = value;
}

bool whole_report(void)
{
    printf("%lu frames in step, %lu different; %lu slow ones; %lu pictures different (%lu pixels); %lu starts\n", frames, bad_frames,
           late, bad_pictures, bad_pixels, starts);
    enum { PIXELS_A_FRAME = 30 }; /* docs/NOTES.md says what the few are; a wrong effect makes hundreds */
    if (bad_pixels > frames * PIXELS_A_FRAME) { printf("the pictures are too different\n"); return false; }
    return !bad_frames && frames;
}
