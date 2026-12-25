/* Music and sound effects.
 *
 * A song is an order of patterns; a pattern is commands for all channels. An instrument is a sound
 * effect: small programs, one for each channel, that write the hardware's registers. The game's
 * effects take a channel over from the music until they end. */
#include "memory.h"

enum { CHANNELS = 4, WAVE_CHANNEL = 2, NOISE_CHANNEL = 3 };
enum { LAST_NOTE = 0x47, SFX_NOTHING = ROM_NO_SOUND /* an "end" */ };

#pragma pack(push, 1)
typedef struct {
    u8 priority;
    u8 channelsFree;           /* a bit for each without an effect; the high nibble for the panning */
    Word sfxTable;             /* 4 pointers for each effect */
    Word sfxBank;
    u8 sfxQueue[4];
    u8 sfxPitch;
    u8 panning;
    u8 sfxDelay[4];
    Word sfxPtr[4];
    struct { u8 bank, unused; } sfxPtrBank[4];
    u8 waveLoaded;             /* never set, so waves are always loaded */
    u8 noWaveSfx;
    u8 musicPlaying;
    u8 musicDelay;
    Word musicPtr;
    Word musicBank;
    Word orderPtr;             /* the next pattern: pointer, bank */
    Word songBank;
    Word instruments;
    Word instrumentsBank;
    u8 unused;
    struct { u8 lo, hi; } noteFreq[4];
    u8 note[4];
    u8 unused2[4];
    struct { u8 lo, hi; } freq[4]; /* what sounds now */
    u8 volume[4];
    u8 tempo;
    u8 slide[4];               /* what the music does to a channel between notes: see Slide */
    struct { u8 a, b; } slideArgs[4];
    struct { u8 step, unused; } slideStep[4];
    struct { u8 lo, hi; } pitchFreq;
} SoundMemory;
#pragma pack(pop)

#define snd ((SoundMemory *)&WRAM1(0xdf80))
_Static_assert(sizeof(SoundMemory) == 0x64, "laid out as the original's");

/* Each channel has five registers: 0 sweep (or on), 1 length and duty, 2 volume, 3 frequency, 4 trigger. */
static void SetReg(int channel, int reg, u8 value) { WriteIo(IO_NR10 + channel * 5 + reg, value); }

/* The table is at the end of its page, and the original only adds to the low byte. */
static const u8 *NoteFreq(u8 note) { return Rom(0, (ROM_NOTES & 0xff00) | (u8)(ROM_NOTES + note * 2)); }

/* Puts a sound effect in the first free place of the queue; it is lost if there is none. */
void PlaySfx(u8 sfx)
{
    for (int i = 0; i < 4; i++) {
        if (snd->sfxQueue[i] == 0xff) {
            snd->sfxQueue[i] = sfx;
            break;
        }
    }
    /* The pitch was meant to be a parameter, but every caller comes through FarCall, which
     * leaves the low byte of this routine's own address there. */
    snd->sfxPitch = 0x4f;
}

/* The channels the music has (free), or those the effects have. */
static void Silence(bool free)
{
    for (int ch = 0; ch < CHANNELS; ch++) {
        if ((snd->channelsFree >> ch & 1) != free) continue;
        if (!free && ch == WAVE_CHANNEL && snd->noWaveSfx) continue;
        if (ch == WAVE_CHANNEL) {
            SetReg(ch, 0, 0);
        } else {
            SetReg(ch, 2, 0);
            SetReg(ch, 4, 0x80);
        }
        snd->sfxPtr[ch].v = SFX_NOTHING;
    }
}

void StopMusic(void)
{
    snd->musicPlaying = 0;
    Silence(true);
}

/* The game never uses the next four. */
void ResumeMusic(void) { snd->musicPlaying = 1; }
void SilenceEffects(void) { Silence(false); }

/* Keeps the wave channel from both the music and the effects. The original stops the first channel's
 * effect here, surely by mistake. */
void HoldWaveChannel(void)
{
    snd->noWaveSfx = 1;
    snd->channelsFree &= ~(0x11 << WAVE_CHANNEL);
    snd->sfxPtr[0].v = SFX_NOTHING;
}

void FreeWaveChannel(void)
{
    snd->noWaveSfx = 0;
    snd->channelsFree |= 0x11 << WAVE_CHANNEL;
}

void InitSound(void)
{
    for (int ch = 0; ch < CHANNELS; ch++) {
        snd->sfxPtr[ch].v = SFX_NOTHING;
        snd->volume[ch] = 0x80;
        snd->sfxQueue[ch] = 0xff;
        snd->slide[ch] = 0;
    }
    snd->channelsFree = snd->panning = snd->waveLoaded = 0xff;
    snd->noWaveSfx = 0;
    WriteIo(IO_NR52, 0xf1);
    WriteIo(IO_NR10, 0);
    StopMusic();
    WriteIo(IO_NR50, 0x77);
    WriteIo(IO_NR51, 0xff);
}

/* A song: the bank and address of its instruments, then its own. */
void PlaySong(u8 song)
{
    const u8 *s = Rom(0, ROM_SONGS + song * 8);
    snd->instrumentsBank.v = RomWord(s);
    snd->instruments.v = RomWord(s + 2);
    u8 bank = s[4];
    u16 order = RomWord(s + 6);

    StopMusic();
    snd->songBank.v = (snd->songBank.v & 0xff00) | bank;
    snd->musicDelay = 1;
    snd->unused = 0;
    snd->priority = 0;
    for (int ch = 0; ch < CHANNELS; ch++) snd->slide[ch] = 0;
    const u8 *first = Rom(bank, order);
    snd->musicPtr.v = RomWord(first);
    snd->musicBank.v = RomWord(first + 2);
    snd->orderPtr.v = order + 4;
    snd->musicPlaying = 1;
}

/* ---- Sound effects ---- */

static void TakeQueuedSfx(void)
{
    for (int i = 0; i < 4 && snd->sfxQueue[i] != 0xff; i++) {
        const u8 *sfx = At(snd->sfxBank.v, snd->sfxTable.v + snd->sfxQueue[i] * 8);
        const u8 *freq = NoteFreq(snd->sfxPitch);
        snd->pitchFreq.lo = freq[0];
        snd->pitchFreq.hi = freq[1];
        for (int ch = 0; ch < CHANNELS; ch++) {
            u16 program = RomWord(sfx + ch * 2);
            if (!program || (ch == WAVE_CHANNEL && snd->noWaveSfx)) continue;
            snd->sfxPtr[ch].v = program;
            snd->sfxPtrBank[ch].bank = snd->sfxBank.v;
            if (ch != NOISE_CHANNEL) {
                snd->freq[ch].lo = freq[0];
                snd->freq[ch].hi = freq[1];
            }
            snd->channelsFree &= ~(0x11 << ch);
            snd->sfxDelay[ch] = 1;
        }
        snd->sfxQueue[i] = 0xff;
    }
}

static void SetPanning(u8 panning)
{
    snd->panning = panning;
    WriteIo(IO_NR51, panning);
}

/* The wave channel has to be on before it is triggered. */
static void SetFreq(int ch, u8 lo, u8 hi)
{
    SetReg(ch, 3, lo);
    if (ch == WAVE_CHANNEL) SetReg(ch, 0, 0x80);
    SetReg(ch, 4, hi);
}

static const u8 *LoadWave(const u8 *p)
{
    u8 wave = *p++;
    if (wave != 0xff && wave == snd->waveLoaded) return p + 16;
    SetReg(WAVE_CHANNEL, 0, 0);
    for (int i = 0; i < 16; i++) WriteIo(IO_WAVE + i, *p++);
    return p;
}

/* Runs a channel's program up to its next wait. */
static void RunSfx(int ch)
{
    enum {
        WAIT, PLAY_PITCH, END, MUSIC_VOLUME, PLAY_FREQ, VOLUME, VOLUME_AND_FREQ,
        PAN_BOTH, PAN_RIGHT, PAN_LEFT, TONE, SWEEP
    };
    const u8 *start = At(snd->sfxPtrBank[ch].bank, snd->sfxPtr[ch].v), *p = start;
    for (bool running = true; running;) {
        switch (*p++) {
        case WAIT:
            snd->sfxDelay[ch] = *p++;
            running = false;
            break;
        case PLAY_PITCH:
            if (ch == NOISE_CHANNEL) {
                SetReg(ch, 4, *p++);
                break;
            }
            SetFreq(ch, snd->freq[ch].lo, *p++ | snd->freq[ch].hi);
            break;
        case END:
            p--; /* and it stays here */
            if (ch == WAVE_CHANNEL) SetReg(ch, 0, 0);
            if (!(snd->channelsFree >> ch & 1)) {
                snd->channelsFree |= 0x11 << ch;
                snd->freq[ch].lo = snd->noteFreq[ch].lo;
                snd->freq[ch].hi = snd->noteFreq[ch].hi;
            }
            running = false;
            break;
        case MUSIC_VOLUME:
            SetReg(ch, 2, ch == WAVE_CHANNEL ? *p : *p | snd->volume[ch]);
            p++;
            break;
        case PLAY_FREQ:
            SetFreq(ch, p[0], p[1]);
            p += 2;
            break;
        case VOLUME:
            SetReg(ch, 2, *p++);
            break;
        case VOLUME_AND_FREQ:
            SetReg(ch, 2, p[0]);
            SetFreq(ch, p[1], p[2]);
            p += 3;
            break;
        case PAN_BOTH: SetPanning(snd->panning | 0x11 << ch); break;
        case PAN_RIGHT: SetPanning((snd->panning | 0x01 << ch) & ~(0x10 << ch)); break;
        case PAN_LEFT: SetPanning((snd->panning | 0x10 << ch) & ~(0x01 << ch)); break;
        case TONE:
            if (ch == WAVE_CHANNEL) p = LoadWave(p);
            else SetReg(ch, ch == NOISE_CHANNEL ? 3 : 1, *p++);
            break;
        case SWEEP: /* the wave and noise have their length here, and the second channel nothing */
            if (ch == 0) SetReg(ch, 0, *p);
            else if (ch != 1) SetReg(ch, 1, *p);
            p++;
            break;
        default: /* no program has one */
            running = false;
            break;
        }
    }
    snd->sfxPtr[ch].v += p - start;
}

/* ---- Music ---- */

enum { SLIDE_NONE, VIBRATO_UP, VIBRATO_DOWN, ARPEGGIO_1, ARPEGGIO_2, ARPEGGIO_3, SLIDE_UP, SLIDE_DOWN };

static void ChangeFreq(int ch, int by)
{
    u16 freq = snd->freq[ch].lo + (snd->freq[ch].hi << 8) + by;
    snd->freq[ch].lo = freq;
    SetReg(ch, 3, freq);
    snd->freq[ch].hi = freq >> 8 & 7;
    SetReg(ch, 4, snd->freq[ch].hi);
}

static void ArpeggioNote(int ch, u8 above)
{
    u8 note = snd->note[ch] + above;
    const u8 *freq = NoteFreq(above && note > LAST_NOTE ? LAST_NOTE : note);
    SetReg(ch, 3, freq[0]);
    SetReg(ch, 4, freq[1]);
}

static void Slide(int ch)
{
    u8 *a = &snd->slideArgs[ch].a, *b = &snd->slideArgs[ch].b;
    switch (snd->slide[ch]) {
    case VIBRATO_UP: case VIBRATO_DOWN: /* a: how many steps each way, b: how many are left */
        ChangeFreq(ch, snd->slide[ch] == VIBRATO_UP ? 1 : -1);
        if (--*b) break;
        *b = *a;
        snd->slide[ch] = snd->slide[ch] == VIBRATO_UP ? VIBRATO_DOWN : VIBRATO_UP;
        break;
    case ARPEGGIO_1: ArpeggioNote(ch, *a); snd->slide[ch] = ARPEGGIO_2; break;
    case ARPEGGIO_2: ArpeggioNote(ch, *b); snd->slide[ch] = ARPEGGIO_3; break;
    case ARPEGGIO_3: ArpeggioNote(ch, 0); snd->slide[ch] = ARPEGGIO_1; break;
    case SLIDE_UP: case SLIDE_DOWN: /* every b frames */
        if (--*a) break;
        *a = *b;
        ChangeFreq(ch, snd->slide[ch] == SLIDE_UP ? snd->slideStep[ch].step : -snd->slideStep[ch].step);
        break;
    }
}

/* Starts an instrument, if no effect has the channel. */
static void PlayInstrument(u8 arg)
{
    int ch = arg & 3;
    if (!(snd->channelsFree >> ch & 1)) return;
    snd->sfxPtr[ch].v = RomWord(At(snd->instrumentsBank.v, snd->instruments.v + (arg >> 2) * 2));
    snd->sfxDelay[ch] = 1;
    snd->sfxPtrBank[ch].bank = snd->instrumentsBank.v;
    snd->freq[ch].lo = snd->noteFreq[ch].lo;
    snd->freq[ch].hi = snd->noteFreq[ch].hi;
}

static void SetNote(int ch, u8 note)
{
    snd->note[ch] = note;
    const u8 *freq = NoteFreq(note);
    snd->noteFreq[ch].lo = freq[0];
    snd->noteFreq[ch].hi = freq[1];
}

/* Runs the pattern up to its next wait. Most arguments have the channel in their low two bits. */
static void RunMusic(void)
{
    enum {
        WAIT, NOTE, INSTRUMENT, MUSIC_VOLUME, VIBRATO, NO_SLIDE, PRIORITY, NEXT_PATTERN, JUMP, STOP,
        TEMPO, WAIT_1, WAIT_2, WAIT_3, WAIT_4, UP, DOWN, ARPEGGIO, DUTY,
        PAN /* the original has the code, but no number for it: this would be the next */
    };
    const u8 *start = At(snd->musicBank.v, snd->musicPtr.v), *p = start;
    for (;;) {
        u8 command = *p++;
        int ch = *p & 3;
        switch (command) {
        case WAIT: snd->musicDelay = *p++; goto save;
        case NOTE:
            ch = p[1] & 3;
            SetNote(ch, p[0]);
            PlayInstrument(p[1]);
            p += 2;
            break;
        case INSTRUMENT: PlayInstrument(*p++); break;
        case MUSIC_VOLUME: snd->volume[ch] = *p++ & 0xf0; break;
        case VIBRATO: {
            u8 steps = *p++ >> 4;
            snd->slide[ch] = VIBRATO_UP;
            snd->slideArgs[ch].a = steps;
            snd->slideArgs[ch].b = (steps & 1) | steps >> 1; /* half the way the first time */
            break;
        }
        case NO_SLIDE: snd->slide[*p++] = SLIDE_NONE; break;
        case PRIORITY: snd->priority = *p++; break;
        case NEXT_PATTERN: {
            const u8 *next = At(snd->songBank.v, snd->orderPtr.v);
            snd->orderPtr.v += 4;
            snd->musicPtr.v = RomWord(next);
            snd->musicBank.v = (snd->musicBank.v & 0xff00) | next[2];
            snd->musicDelay = 1;
            return;
        }
        case JUMP: snd->orderPtr.v += RomWord(p); p += 2; break;
        case STOP: snd->musicPlaying = 0; p--; goto save;
        case TEMPO: snd->tempo = *p++; break;
        case WAIT_1: case WAIT_2: case WAIT_3: case WAIT_4:
            snd->musicDelay = snd->tempo * (command - WAIT_1 + 1);
            goto save;
        case UP: case DOWN:
            snd->slide[ch] = command == UP ? SLIDE_UP : SLIDE_DOWN;
            snd->slideArgs[ch].a = snd->slideArgs[ch].b = *p >> 4;
            snd->slideStep[ch].step = (*p >> 2 & 3) + 1;
            p++;
            break;
        case ARPEGGIO:
            ch = p[1] & 3;
            snd->slideArgs[ch].a = p[0] >> 4;
            snd->slideArgs[ch].b = p[0] & 15;
            snd->slide[ch] = ARPEGGIO_1;
            p += 2;
            break;
        case DUTY:
            if (ch < WAVE_CHANNEL) SetReg(ch, 1, *p & 0xfc);
            if (ch == WAVE_CHANNEL && !snd->noWaveSfx) SetReg(ch, 2, *p & 0xfc);
            p++;
            break;
        case PAN: WriteIo(IO_NR51, ~(*p++ & snd->channelsFree)); break;
        default: goto save; /* no song has one */
        }
    }
save:
    snd->musicPtr.v += p - start;
}

/* Once a frame. */
void UpdateSound(void)
{
    TakeQueuedSfx();
    for (int ch = 0; ch < CHANNELS; ch++)
        if (!--snd->sfxDelay[ch]) RunSfx(ch);
    if (!snd->musicPlaying) return;
    for (int ch = 0; ch < NOISE_CHANNEL; ch++)
        if (snd->channelsFree >> ch & 1) Slide(ch);
    if (!--snd->musicDelay) RunMusic();
}
