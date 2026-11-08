/* TikuSDR without a radio: the model's lines and band, then the whole app
 * against a fake board on a pseudo-terminal -- handoff, start, a spectrum,
 * the waterfall, a recording made and played back, spectra exported as
 * CSV and the window as a picture, a recording opened from Tracker, and
 * the board given back.
 * SPDX-License-Identifier: Apache-2.0 */
#define _GNU_SOURCE       /* posix_openpt and ptsname_r, on glibc too */
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdarg.h>
#include <errno.h>

static int control_calls, control_bits, control_fail;

/** @brief Record an atomic modem-line assertion on the simulated C5 USB port. */
static int sdr_test_ioctl(int fd, unsigned long request, ...)
{
    va_list args;
    assert(fd >= 0 && request == TIOCMBIS);
    va_start(args, request);
    control_bits = *va_arg(args, int *);
    va_end(args);
    control_calls++;
    if (control_fail) { errno = EIO; return -1; }
    return 0;
}

#define ioctl sdr_test_ioctl
#include "../../apps/sdr/tiku_sdr_app.c"
#include "../../apps/sdr/tiku_sdr_link.c"
#include "../../apps/sdr/tiku_sdr_p4.c"
#include "../../apps/sdr/tiku_sdr_transmit.c"
#include "../../apps/sdr/tiku_sdr_marker.c"
#include "../../apps/sdr/tiku_sdr_model.c"
#include "../../apps/sdr/tiku_sdr_navigation.c"
#include "../../apps/sdr/tiku_sdr_workspace.c"
#include "../../apps/sdr/tiku_sdr_measure.c"
#include "../../apps/sdr/tiku_sdr_acquisition.c"
#include "../../apps/sdr/tiku_sdr_splash.c"
#include "../../apps/sdr/tiku_sdr_tape.c"
#include "../../apps/sdr/tiku_sdr_view.c"
#undef ioctl

#define PROMPT "\r\ntikuOS:/> "

static char slave_path[128], lent[64];      /* the board last let go */
static int frames, released, reclaimed, menus_seen;
static int cards, abouts, card_frames, raised, placed_as;
static uint32_t shut;                       /* the window last closed    */
static const uint32_t *last_px;
static int asked_mode = -1;                 /* the file panel last asked */
static tiku_menuset_t last_menus;           /* the menus last published  */
static char asked_start[512], asked_name[160];

/** @brief Whether @p m shows the 2.4 GHz band, the wide view it opens with. */
static int is_band(const sdr_model_t *m)
{
    return m->start == SDR_BAND_START && m->stop == SDR_BAND_STOP;
}

/** @brief The desktop's open: the window TikuSDR asks for, 7, its splash
 *         first, 8, or its About box, 9. */
static uint32_t opened(void *ctx, const char *title, int w, int h)
{
    (void)ctx;
    if (w == SDR_SPLASH_W && h == SDR_SPLASH_H) {
        if (!strcmp(title, "About TikuSDR")) return abouts++, 9;
        assert(!strcmp(title, "TikuSDR"));
        return cards++, 8;
    }
    assert(!strcmp(title, "TikuSDR") && w == SDR_W && h == SDR_H);
    return 7;
}

/** @brief A frame shown, the window's pixels kept. */
static int frame(void *ctx, uint32_t id, const uint32_t *px, int w, int h)
{
    (void)ctx;
    assert((id == 7 || id == 8 || id == 9) && w > 0 && h > 0);
    if (id != 7) return card_frames++, 1;
    last_px = px;
    frames++;
    return 1;
}

/** @brief A window closed by TikuSDR. */
static void close_window(void *ctx, uint32_t id)
{
    (void)ctx;
    shut = id;
}

/** @brief A window placed, by role. */
static int place(void *ctx, uint32_t id, int role)
{
    (void)ctx;
    assert(id == 8 || id == 9);
    placed_as = role;
    return 1;
}

/** @brief A window brought forward. */
static int raise_window(void *ctx, uint32_t id)
{
    (void)ctx;
    assert(id == 9);
    raised++;
    return 1;
}

/** @brief TikuSDR started, and its splash sent away by a key: the window
 *         opens in its place. */
static sdr_t *started(const tiku_app_services_t *services)
{
    tiku_event_t key = {.type = TIKU_EVENT_KEY_DOWN, .key = TIKU_KEY_ESCAPE};
    void *state = NULL;
    sdr_t *st;

    assert(tiku_sdr_app.start(&state, services) == 0 && state);
    st = state;
    assert(st->splash && st->splash_id == 8 && !st->id);
    assert(tiku_sdr_app.event_in(st, 8, &key) == 0);
    assert(!st->splash && shut == 8 && st->id == 7);
    return st;
}

/** @brief The menus, the first of them SDR, kept. */
static int menus(void *ctx, uint32_t id, const tiku_menuset_t *m)
{
    (void)ctx;
    (void)id;
    assert(m->nmenu >= 2 && !strcmp(m->menu[0].title, "SDR"));
    last_menus = *m;
    menus_seen++;
    return 1;
}

/** @brief Whether the menus last published offer @p command for use:
 *         1 or 0, or -1 when no menu holds it. */
static int offered(int command)
{
    for (int i = 0; i < last_menus.nmenu; i++)
        for (int j = 0; j < last_menus.menu[i].nitem; j++)
            if (last_menus.menu[i].item[j].command == command)
                return last_menus.menu[i].item[j].enabled;
    return -1;
}

/** @brief Whether the menus last published mark @p command as on: 1 or 0,
 *         or -1 when no menu holds it. */
static int marked(int command)
{
    for (int i = 0; i < last_menus.nmenu; i++)
        for (int j = 0; j < last_menus.menu[i].nitem; j++)
            if (last_menus.menu[i].item[j].command == command)
                return last_menus.menu[i].item[j].marked;
    return -1;
}

/** @brief One board mounted, "c61". */
static int names(void *ctx, char *out, size_t max)
{
    (void)ctx;
    snprintf(out, max, "c61\n");
    return 1;
}

static const char *told;                    /* NULL: the desktop has not
                                               said its boards yet      */
static const char *current = "";

/** @brief The boards as the desktop last said them, -1 before it has, as
 *         an application out of process hears them. */
static int names_told(void *ctx, char *out, size_t max)
{
    (void)ctx;
    snprintf(out, max, "%s", told ? told : "");
    return told ? (int)strlen(out) : -1;
}

/** @brief Each board's MCU, as its name says: nrf* an nRF54L15, esp* an
 *         ESP32-C61, anything else a board that never said. */
static int mcu_named(void *ctx, const char *board, char *out, size_t max)
{
    (void)ctx;
    snprintf(out, max, "%s", !strncmp(board, "nrf", 3) ? "nRF54L15" :
             !strncmp(board, "esp32-c5", 8) ? "ESP32-C5" :
             !strncmp(board, "esp", 3) ? "ESP32-C61" : "");
    return (int)strlen(out);
}

/** @brief The desktop's current device. */
static int current_named(void *ctx, char *out, size_t max)
{
    (void)ctx;
    snprintf(out, max, "%s", current);
    return (int)strlen(out);
}

/** @brief A board's port: the pseudo-terminal's far end, which only the
 *         board the desktop says it let go of ever opens. */
static int port(void *ctx, const char *board, char *out, size_t max)
{
    (void)ctx;
    (void)board;
    snprintf(out, max, "%s", slave_path);
    return 1;
}

/** @brief The board's MCU. */
static int mcu(void *ctx, const char *board, char *out, size_t max)
{
    (void)ctx;
    (void)board;
    snprintf(out, max, "esp32c61");
    return 1;
}

/** @brief A board let go, counted and named. */
static int release(void *ctx, const char *board)
{
    (void)ctx;
    snprintf(lent, sizeof lent, "%s", board);
    released++;
    return 1;
}

/** @brief The board taken back, the one that was lent, counted. */
static int reclaim_board(void *ctx, const char *board)
{
    (void)ctx;
    assert(!strcmp(board, lent));
    reclaimed++;
    return 1;
}

/** @brief The desktop's file panel: the question kept, the test answers. */
static int panel(void *ctx, uint32_t id, int mode, const char *start,
                 const char *name)
{
    (void)ctx;
    assert(id == 7);
    asked_mode = mode;
    snprintf(asked_start, sizeof asked_start, "%s", start ? start : "");
    snprintf(asked_name, sizeof asked_name, "%s", name ? name : "");
    return 1;
}

/** @brief The lines in the file at @p path. */
static long file_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    long n = 0;
    int c;

    if (!f) return -1;
    while ((c = fgetc(f)) != EOF) n += c == '\n';
    fclose(f);
    return n;
}

/** @brief Whether the file at @p path holds @p needle. */
static int file_has(const char *path, const char *needle)
{
    static char text[65536];
    FILE *f = fopen(path, "r");
    size_t n;

    if (!f) return 0;
    n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = '\0';
    return strstr(text, needle) != NULL;
}

/** @brief The fake board says @p text, all of it. */
static void say(int master, const char *text)
{
    size_t n = strlen(text);

    assert(write(master, text, n) == (ssize_t)n);
}

/** @brief A SPEC line at @p hz: @p n bins of @p base, @p peak at bin @p at. */
static void spec_at(char *out, size_t max, int centre, long hz, int n,
                    int base, int at, int peak)
{
    int k = snprintf(out, max, "SPEC %d %ld 76 %d ", centre, hz, n);

    for (int j = 0; j < n; j++)
        k += snprintf(out + k, max - (size_t)k, "%02x", j == at ? peak : base);
}

/** @brief The same at 40 MS/s, Live's rate and a sweep's. */
static void spec_line(char *out, size_t max, int centre, int n, int base,
                      int at, int peak)
{
    spec_at(out, max, centre, 40000000, n, base, at, peak);
}

/** @brief A SPEC line of @p n bins of @p base, heard at gain index @p gain
 *         the board held. */
static void held_line(char *out, size_t max, int centre, int n, int base,
                      int gain)
{
    int k = snprintf(out, max, "SPEC %d 40000000 %d %d ", centre, gain, n);

    for (int j = 0; j < n; j++)
        k += snprintf(out + k, max - (size_t)k, "%02x", base);
    snprintf(out + k, max - (size_t)k, " held");
}

/** @brief Held lines: raised by the steps their gain was held below the
 *         board's hold, and a held sweep's slices joined as heard -- a
 *         slice one wide signal fills keeps its height. */
static void held_tests(void)
{
    sdr_model_t m;
    char line[1200];

    sdr_model_init(&m);
    held_line(line, sizeof line, 2437, 256, 100, 60);
    assert(sdr_model_line(&m, line) == 1);
    assert(m.held && m.gain == 60 && m.db[0] == 50.0f);
    held_line(line, sizeof line, 2437, 256, 100, 44);       /* it clipped */
    assert(sdr_model_line(&m, line) == 1);
    assert(m.held && m.gain == 44 && m.db[0] == 66.0f);
    spec_line(line, sizeof line, 2437, 256, 100, -1, 0);    /* the AGC's */
    assert(sdr_model_line(&m, line) == 1);
    assert(!m.held && m.gain == 76 && m.db[0] == 50.0f);

    sdr_model_range(&m, SDR_BAND_START, SDR_BAND_STOP);
    for (int c = m.first; c <= m.last; c += SDR_SLICE_STEP) {
        /* Slice 2436 filled by a wide signal 30 dB over the rest; 2468
         * clipped at the hold, taken again 16 steps lower. */
        held_line(line, sizeof line, c, 128, c == 2436 ? 140 :
                  c == 2468 ? 48 : 80, c == 2468 ? 44 : 60);
        assert(sdr_model_line(&m, line) == 0);
    }
    assert(sdr_model_line(&m, "SWEEP 6") == 1);
    assert(m.db[sdr_model_bin(&m, 2436.0)] == 70.0f);
    assert(m.db[sdr_model_bin(&m, 2404.0)] == 40.0f);
    assert(m.db[sdr_model_bin(&m, 2468.0)] == 40.0f);
    for (int j = 0; j < m.n; j++) assert(m.db[j] >= 40.0f);  /* no gaps */
}

/** @brief Lines, the model's way: parsing, stale tunings, the band. */
static void model_tests(void)
{
    sdr_model_t m;
    char line[1200], ch[96], cmd[64];

    sdr_model_init(&m);
    /* Live: 24 MHz about 2437, the flat middle of a 40 MS/s capture. */
    assert(!m.sweep && m.start == 2425 && m.stop == 2449 && m.tune == 2437);
    assert(m.rate == 1 && m.k0 == 52 && m.n == 153 && sdr_model_is_live(&m));
    spec_line(line, sizeof line, 2437, 256, 100, 160, 180);
    assert(sdr_model_line(&m, line) == 1);
    assert(m.db[160 - 52] == 90.0f && m.db[0] == 50.0f && m.gain == 76);
    assert(m.spectra == 1 && m.wf_count == 1 && m.fresh);
    assert(fabs(sdr_model_freq(&m, 76) - 2437.0) < 1e-9);
    assert(sdr_model_bin(&m, 2437.0) == 76 && sdr_model_bin(&m, 2300) == -1);
    spec_line(line, sizeof line, 2442, 256, 100, 0, 100);
    assert(sdr_model_line(&m, line) == 0);            /* an older tuning */
    assert(sdr_model_line(&m, "SPEC 2437 40000000 76 256 zz") == -1);
    assert(sdr_model_line(&m, "hello") == -1);
    assert(!strcmp(sdr_command(&m, cmd, sizeof cmd), "sdr spec 2437 1 256"));

    sdr_model_range(&m, SDR_BAND_START, SDR_BAND_STOP);
    assert(m.sweep && is_band(&m) && !sdr_model_is_live(&m));
    assert(m.first == 2404 && m.last == 2484 && m.n == 307 && m.wf_count == 0);
    /* The tail of a sweep begun before Band hears part of the band only:
     * no frame of it, or the rest would read as 0 dB. */
    spec_line(line, sizeof line, 2484, 128, 80, -1, 0);
    assert(sdr_model_line(&m, line) == 0);
    assert(sdr_model_line(&m, "SWEEP 6") == 0 && m.wf_count == 0 && !m.fresh);
    for (int c = m.first; c <= m.last; c += SDR_SLICE_STEP) {
        /* Slice 2420 carries a narrow peak at +6 MHz: BLE 38, 2426 MHz. */
        spec_line(line, sizeof line, c, 128, 80 + (c - 2404) / 16, c == 2420 ?
                  64 + 6 * 128 / 40 : -1, 200);
        assert(sdr_model_line(&m, line) == 0);
    }
    assert(sdr_model_line(&m, "SWEEP 6") == 1 && m.wf_count == 1);
    /* Each slice's floor levelled to 40 dB; the peak keeps its height
     * over its own floor (200 over 81, in half-dB). */
    assert(m.db[sdr_model_bin(&m, 2426.0)] == 99.5f);
    assert(m.db[sdr_model_bin(&m, 2404.0)] == 40.0f);
    assert(m.db[sdr_model_bin(&m, 2484.0)] == 40.0f);
    for (int j = 0; j < m.n; j++) assert(m.db[j] >= 40.0f);  /* no gaps */
    assert(!m.seen[0]);
    assert(!strcmp(sdr_command(&m, cmd, sizeof cmd),
                   "sdr sweep 2404 2484 16 1 128"));

    sdr_channels(2437.0, ch, sizeof ch);
    assert(strstr(ch, "Wi-Fi 4-8"));
    sdr_channels(2426.0, ch, sizeof ch);
    assert(strstr(ch, "BLE 38 (advertising)"));
    sdr_channels(2415.0, ch, sizeof ch);
    assert(strstr(ch, "802.15.4 13"));
    sdr_channels(2404.0, ch, sizeof ch);
    assert(strstr(ch, "BLE 0") && !strstr(ch, "advertising"));
    assert(sdr_palette(-1.0f) == TIKU_RGB(0, 0, 96));
    assert(sdr_palette(2.0f) == TIKU_RGB(230, 20, 20));
}

/** @brief Ranges: fitted to what the board gives; one spectrum at the
 *         narrowest rate that holds the view, its own bins shown; sweeps
 *         past 40 MHz, short ones no frame, moved down whole at the
 *         board's top; frequencies as text, both ways. */
static void range_tests(void)
{
    sdr_model_t m;
    double a, b, v;
    char line[1200], cmd[64], t[32];

    a = 2100, b = 2150, sdr_range_fit(&a, &b);
    assert(a == 2200 && b == 2250);
    a = 2800, b = 2600, sdr_range_fit(&a, &b);
    assert(a == 2500 && b == 2700);
    a = 1000, b = 9000, sdr_range_fit(&a, &b);
    assert(a == 2200 && b == 2700);
    a = 2437, b = 2437.2, sdr_range_fit(&a, &b);
    assert(fabs(a - 2436.6) < 1e-9 && fabs(b - 2437.6) < 1e-9);
    a = 2437.0004, b = 2440, sdr_range_fit(&a, &b);
    assert(a == 2437.0);

    sdr_model_init(&m);
    /* 2 MHz about BLE 38: 4 MS/s in 15.625 kHz bins, 64 to 192 shown. */
    sdr_model_range(&m, 2425, 2427);
    assert(!m.sweep && m.tune == 2426 && m.rate == 5);
    assert(m.k0 == 64 && m.n == 129 && m.lo_mhz == 2425 &&
           m.bin_mhz == 0.015625);
    assert(!strcmp(sdr_command(&m, cmd, sizeof cmd), "sdr spec 2426 5 256"));
    spec_at(line, sizeof line, 2426, 4000000, 256, 100, 160, 180);
    assert(sdr_model_line(&m, line) == 1);
    assert(m.db[sdr_model_bin(&m, 2426.5)] == 90.0f && m.db[0] == 50.0f);
    spec_line(line, sizeof line, 2426, 256, 100, 0, 100);   /* 40 MS/s */
    assert(sdr_model_line(&m, line) == 0 && m.spectra == 1);
    sdr_model_field(&m, SDR_F_CENTER, t, sizeof t);
    assert(!strcmp(t, "2426"));
    sdr_model_field(&m, SDR_F_SPAN, t, sizeof t);
    assert(!strcmp(t, "2"));
    sdr_model_field(&m, SDR_F_START, t, sizeof t);
    assert(!strcmp(t, "2425"));
    sdr_model_field(&m, SDR_F_STOP, t, sizeof t);
    assert(!strcmp(t, "2427"));
    /* Off the whole MHz by a quarter: 6.5 MHz wants 7 of the 8 MS/s. */
    sdr_model_range(&m, 2430, 2436.5);
    assert(!m.sweep && m.tune == 2433 && m.rate == 4);
    sdr_model_range(&m, 2430, 2440);
    assert(m.rate == 3 && m.k0 == 0 && m.n == 256);
    sdr_model_range(&m, 2420, 2440);         /* one capture: live too */
    assert(m.rate == 2 && sdr_model_is_live(&m));
    sdr_model_range(&m, 2425, 2449);
    assert(!m.sweep && m.rate == 1 && sdr_model_is_live(&m));
    /* Past 24 MHz a 40 MS/s capture is no longer flat: swept instead. */
    sdr_model_range(&m, 2425, 2450);
    assert(m.sweep && m.first == 2433 && m.last == 2449);
    sdr_model_range(&m, 2400, 2440);
    assert(m.sweep && m.first == 2408 && m.last == 2440 && m.n == 128);
    /* A version 1 recording held 40 MHz in one spectrum. */
    m.one_max = SDR_ONE_V1;
    sdr_model_range(&m, 2417, 2457);
    assert(!m.sweep && m.rate == 1 && m.k0 == 0 && m.n == 256);
    m.one_max = SDR_LIVE_SPAN;

    /* Wider, swept from the first slice that reaches the start. */
    sdr_model_range(&m, 2417, 2458);
    assert(m.sweep && m.first == 2425 && m.last == 2457 && m.n == 131);
    assert(!strcmp(sdr_command(&m, cmd, sizeof cmd),
                   "sdr sweep 2425 2457 16 1 128"));
    spec_line(line, sizeof line, 2425, 128, 80, -1, 0);
    assert(sdr_model_line(&m, line) == 0);
    spec_line(line, sizeof line, 2457, 128, 80, -1, 0);
    assert(sdr_model_line(&m, line) == 0);
    assert(sdr_model_line(&m, "SWEEP 2") == 0 && !m.fresh);  /* one short */
    for (int c = m.first; c <= m.last; c += SDR_SLICE_STEP) {
        spec_line(line, sizeof line, c, 128, 80, -1, 0);
        assert(sdr_model_line(&m, line) == 0);
    }
    assert(sdr_model_line(&m, "SWEEP 3") == 1 && m.fresh);
    for (int j = 0; j < m.n; j++) assert(m.db[j] == 40.0f);  /* no gaps */
    /* All 500 MHz: 32 slices, the last moved down onto the board's top. */
    sdr_model_range(&m, 2200, 2700);
    assert(m.sweep && m.first == 2204 && m.last == 2700 && m.n == SDR_BINS);
    for (int c = m.first; c <= m.last; c += SDR_SLICE_STEP) {
        spec_line(line, sizeof line, c, 128, 80, -1, 0);
        assert(sdr_model_line(&m, line) == 0);
    }
    assert(sdr_model_line(&m, "SWEEP 32") == 1);
    for (int j = 0; j < m.n; j++) assert(m.db[j] == 40.0f);  /* no gaps */

    sdr_mhz_text(2437, t, sizeof t);
    assert(!strcmp(t, "2437"));
    sdr_mhz_text(2437.5, t, sizeof t);
    assert(!strcmp(t, "2437.5"));
    sdr_mhz_text(2402.125, t, sizeof t);
    assert(!strcmp(t, "2402.125"));
    sdr_mhz_text(0.5, t, sizeof t);
    assert(!strcmp(t, "0.5"));
    sdr_mhz_text(2437.0004, t, sizeof t);
    assert(!strcmp(t, "2437"));
    assert(sdr_mhz_parse("2437", &v) && v == 2437);
    assert(sdr_mhz_parse(" 2437.5 ", &v) && v == 2437.5);
    assert(sdr_mhz_parse("2.4375 GHz", &v) && v == 2437.5);
    assert(sdr_mhz_parse("500k", &v) && v == 0.5);
    assert(sdr_mhz_parse("40 MHz", &v) && v == 40);
    assert(sdr_mhz_parse("2426.5mhz", &v) && v == 2426.5);
    assert(!sdr_mhz_parse("", &v) && !sdr_mhz_parse("abc", &v));
    assert(!sdr_mhz_parse("2437,5", &v) && !sdr_mhz_parse(".", &v));
    assert(!sdr_mhz_parse("12x", &v) && !sdr_mhz_parse("1.2.3", &v));
    assert(!sdr_mhz_parse("-5", &v) && !sdr_mhz_parse("GHz", &v));
}

/** @brief One spectrum of the view's tuning, 40 MS/s in 256 bins, of the
 *         half-decibel values @p v, taken as the board's. */
static void frame_of(sdr_model_t *m, const unsigned char *v)
{
    char line[1200];
    int k = snprintf(line, sizeof line, "SPEC %d 40000000 76 256 ", m->tune);

    for (int j = 0; j < 256; j++)
        k += snprintf(line + k, sizeof line - (size_t)k, "%02x", v[j]);
    assert(sdr_model_line(m, line) == 1);
}

/** @brief Traces and markers, the model's way: an average over its count,
 *         the holds; peaks counted by how far they rise, a flat top once at
 *         its middle; markers on the highest, moved down and across them,
 *         out on the free peaks, read out against M1; a drifting peak
 *         followed unless held or no longer asked; a marker let go on a
 *         peak, kept on a flat floor; a new view; the trace each reads. */
static void marker_tests(void)
{
    sdr_model_t m;
    unsigned char v[256];
    int bins[16];
    char t[96];

    sdr_model_init(&m);
    assert(m.type[0] == SDR_T_AVG && m.type[1] == SDR_T_OFF &&
           m.type[2] == SDR_T_OFF && m.avg_count == 4);
    assert(!sdr_marks_out(&m) && m.track && m.mark_held == -1);
    m.one_max = SDR_ONE_V1;             /* 40 MHz in one spectrum, so its */
    sdr_model_range(&m, 2417, 2457);    /* bins are the board's own       */
    memset(v, 100, sizeof v);                   /* a 50 dB floor */
    frame_of(&m, v);
    v[10] = 180;                                /* 90 dB, once */
    frame_of(&m, v);
    assert(m.avg[10] == 60.0f && m.peak[10] == 90.0f && m.low[10] == 50.0f);
    assert(sdr_trace(&m, SDR_T_MAX) == m.peak && !sdr_trace(&m, SDR_T_OFF));
    sdr_model_clear(&m);
    assert(m.avg[10] == 90.0f && m.peak[10] == 90.0f && m.low[10] == 90.0f);

    m.type[0] = SDR_T_WRITE;                    /* markers on the latest */
    memset(v, 100, sizeof v);
    v[60] = 200;                                /* 100 dB */
    v[139] = v[140] = v[141] = 180;             /* 90 dB, flat on top */
    v[200] = 160;                               /* 80 dB */
    v[100] = 110;                               /* 5 dB: no peak */
    frame_of(&m, v);
    assert(sdr_peaks(&m, m.db, bins, 16) == 3 && bins[0] == 60 &&
           bins[1] == 140 && bins[2] == 200);
    assert(sdr_peaks(&m, m.db, bins, 2) == 2);

    sdr_mark_on(&m, 0);
    assert(sdr_marks_out(&m) && sdr_mark_bin(&m, 0) == 60);
    assert(sdr_mark_peak(&m, 0, SDR_TO_NEXT) && sdr_mark_bin(&m, 0) == 140);
    assert(sdr_mark_peak(&m, 0, SDR_TO_NEXT) && sdr_mark_bin(&m, 0) == 200);
    assert(!sdr_mark_peak(&m, 0, SDR_TO_NEXT) && sdr_mark_bin(&m, 0) == 200);
    assert(sdr_mark_peak(&m, 0, SDR_TO_LEFT) && sdr_mark_bin(&m, 0) == 140);
    assert(sdr_mark_peak(&m, 0, SDR_TO_LEFT) && sdr_mark_bin(&m, 0) == 60);
    assert(!sdr_mark_peak(&m, 0, SDR_TO_LEFT) && sdr_mark_bin(&m, 0) == 60);
    assert(sdr_mark_peak(&m, 0, SDR_TO_RIGHT) && sdr_mark_bin(&m, 0) == 140);
    assert(sdr_mark_peak(&m, 0, SDR_TO_HIGHEST) && sdr_mark_bin(&m, 0) == 60);
    assert(!sdr_mark_peak(&m, 1, SDR_TO_HIGHEST));      /* not out */
    sdr_mark_text(&m, 0, t, sizeof t);
    assert(!strcmp(t, "M1  2426.375 MHz  100.0 dB"));

    /* More come out on the free peaks, highest first, then the middle. */
    sdr_mark_on(&m, 1);
    sdr_mark_on(&m, 2);
    sdr_mark_on(&m, 3);
    assert(sdr_mark_bin(&m, 1) == 140 && sdr_mark_bin(&m, 2) == 200 &&
           sdr_mark_bin(&m, 3) == 128);
    sdr_mark_text(&m, 1, t, sizeof t);
    assert(!strcmp(t, "M2  2438.875 MHz   90.0 dB   Δ +12.500 MHz  -10.0 dB"));
    sdr_mark_off(&m, 0);
    assert(!m.mark[0].on && sdr_marks_out(&m));
    sdr_mark_text(&m, 1, t, sizeof t);
    assert(!strcmp(t, "M2  2438.875 MHz   90.0 dB"));
    for (int k = 1; k < SDR_MARKERS; k++) sdr_mark_off(&m, k);
    assert(!sdr_marks_out(&m));

    /* Out on a peak that then drifts three bins a frame: followed. */
    memset(v, 100, sizeof v);
    v[60] = 200;
    frame_of(&m, v);
    sdr_mark_on(&m, 0);
    assert(sdr_mark_bin(&m, 0) == 60);
    for (int at = 63; at <= 69; at += 3) {
        memset(v, 100, sizeof v);
        v[at] = 200;
        frame_of(&m, v);
        assert(sdr_mark_bin(&m, 0) == at);
    }
    memset(v, 100, sizeof v);
    v[72] = 200;
    m.mark_held = 0;                            /* the pointer has it */
    frame_of(&m, v);
    assert(sdr_mark_bin(&m, 0) == 69);
    m.mark_held = -1;
    m.track = 0;
    frame_of(&m, v);
    assert(sdr_mark_bin(&m, 0) == 69);
    m.track = 1;
    frame_of(&m, v);
    assert(sdr_mark_bin(&m, 0) == 72);

    /* By hand: where it is let go, on the peak there while following,
     * and kept where it is on a flat floor. */
    sdr_mark_at(&m, 0, sdr_model_freq(&m, 75), 0);
    assert(sdr_mark_bin(&m, 0) == 75);
    sdr_mark_at(&m, 0, sdr_model_freq(&m, 75), 1);
    assert(sdr_mark_bin(&m, 0) == 72);
    sdr_mark_at(&m, 0, sdr_model_freq(&m, 30), 1);
    assert(sdr_mark_bin(&m, 0) == 30);
    m.track = 0;
    sdr_mark_at(&m, 0, sdr_model_freq(&m, 75), 1);
    assert(sdr_mark_bin(&m, 0) == 75);
    m.track = 1;

    /* A new view keeps its frequency; outside it, the readout says so and
     * a peak move starts from the highest. */
    sdr_model_range(&m, 2460, 2500);
    sdr_mark_text(&m, 0, t, sizeof t);
    assert(!strcmp(t, "M1  2428.719 MHz"));
    memset(v, 100, sizeof v);
    v[50] = 190;
    frame_of(&m, v);
    assert(sdr_mark_bin(&m, 0) == -1 && m.mark[0].on && !m.mark[1].on);
    sdr_mark_text(&m, 0, t, sizeof t);
    assert(!strcmp(t, "M1  2428.719 MHz  outside the view"));
    assert(sdr_mark_peak(&m, 0, SDR_TO_NEXT) && sdr_mark_bin(&m, 0) == 50);

    /* Each marker reads its own trace; one that is off, the latest. */
    assert(sdr_mark_trace(&m, 0) == m.db);
    m.mark[0].trace = 1;
    m.type[1] = SDR_T_MAX;
    assert(sdr_mark_trace(&m, 0) == m.peak);
    m.type[1] = SDR_T_OFF;
    assert(sdr_mark_trace(&m, 0) == m.db);
}

/** @brief The graticule's scale: its top on whole tens over the traces,
 *         the narrowest division that holds them, wider at once, narrower
 *         only with a fifth to spare, so it does not flap. */
static void scale_tests(void)
{
    sdr_model_t m;
    unsigned char v[256];

    sdr_model_init(&m);
    m.type[0] = SDR_T_WRITE;
    memset(v, 100, sizeof v);                   /* 50 dB */
    for (int j = 0; j < 256; j += 8) v[j] = 112;    /* 56 dB, here and there */
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.scale_hi == 60.0f && m.div == 2.0f && m.scale_lo == 40.0f);
    v[60] = 190;                                /* 95 dB: wider at once */
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.scale_hi == 100.0f && m.div == 10.0f && m.scale_lo == 0.0f);
    v[60] = 100;                                /* gone: room to spare */
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.scale_hi == 60.0f && m.div == 2.0f);
    m.div = 5.0f;                               /* 19 dB to hold: kept */
    memset(v, 94, sizeof v);
    for (int j = 0; j < 256; j += 8) v[j] = 112;
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.scale_hi == 60.0f && m.div == 5.0f);
    memset(v, 104, sizeof v);                   /* 14 dB: narrower */
    for (int j = 0; j < 256; j += 8) v[j] = 112;
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.div == 2.0f && m.floor_db == 40.0f);  /* 20 dB of colour */
    m.manual_scale = m.manual_color = 1;
    m.scale_hi = 120; m.scale_lo = 20; m.div = 10;
    m.floor_db = 25; m.ceiling_db = 115;
    memset(v, 240, sizeof v);
    frame_of(&m, v);
    sdr_model_scale(&m);
    assert(m.scale_hi == 120 && m.scale_lo == 20 && m.div == 10);
    assert(m.floor_db == 25 && m.ceiling_db == 115);
    m.manual_scale = 0;
    sdr_model_scale(&m);
    assert(m.scale_hi > 120 && m.floor_db == 25 && m.ceiling_db == 115);
    m.manual_color = 0;
    sdr_model_scale(&m);
    assert(m.ceiling_db == m.scale_hi && m.floor_db != 25);
}

/** @brief What the fake board read, up to a return. */
static void board_read(int master, char *out, size_t max)
{
    size_t n = 0;

    for (int i = 0; i < 400 && n + 1 < max; i++) {
        ssize_t r = read(master, out + n, max - 1 - n);
        if (r > 0) n += (size_t)r;
        out[n] = '\0';
        if (n && out[n - 1] == '\r') return;
        usleep(1000);
    }
}

/** @brief The app's tick a few times, the clock moving. */
static void ticks(void *st, int64_t *now, int count)
{
    for (int i = 0; i < count; i++) {
        *now += 60000;
        tiku_sdr_app.tick(st, *now);
    }
}

/** @brief A spectrum and a band sweep recorded, the place from the Save
 *         panel's answer; 'r' stops it, and the file says what it holds. */
static void record(sdr_t *st, int master, int64_t *now, const char *dir)
{
    char path[512], got[256], line[1200];
    const char *home = getenv("HOME");
    tiku_event_t r = {.type = TIKU_EVENT_KEY_DOWN, .key = 'r'};

    snprintf(path, sizeof path, "%s/rec.sdrlog", dir);
    assert(sdr_enabled(st, CMD_RECORD) && !sdr_enabled(st, CMD_REPLAY));
    assert(tiku_sdr_app.pick(st, st->id, CMD_RECORD) == 0);
    assert(asked_mode == TIKU_APP_PICK_SAVE && st->asking == CMD_RECORD);
    assert(!strcmp(asked_start, home ? home : ""));
    assert(!strncmp(asked_name, "TikuSDR c61 20", 14) &&
           strstr(asked_name, ".sdrlog"));
    tiku_sdr_app.picked(st, st->id, path);
    assert(st->rec.file && !strcmp(st->note, "Recording to rec.sdrlog."));
    assert(!strcmp(st->tape_dir, dir) && !strcmp(sdr_label(st, CMD_RECORD),
                                                 "Recording"));

    /* The spectrum already asked for arrives, and is written. */
    spec_line(line, sizeof line, 2437, 256, 112, 150, 200);
    strcat(line, PROMPT);
    say(master, line);
    ticks(st, now, 4);
    assert(st->rec.frames == 1);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr spec 2437 1 256\r"));

    /* Band: the change is written, then a sweep's six slices. */
    assert(tiku_sdr_app.pick(st, st->id, CMD_LIVE) == 0);
    say(master, PROMPT);                    /* the spec in flight, done */
    ticks(st, now, 2);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr sweep 2404 2484 16 1 128\r"));
    for (int c = 2404; c <= 2484; c += SDR_SLICE_STEP) {
        spec_line(line, sizeof line, c, 128, 90, c == 2420 ? 83 : -1, 220);
        strcat(line, "\r\n");
        say(master, line);
        ticks(st, now, 1);
    }
    say(master, "SWEEP 6" PROMPT);
    ticks(st, now, 3);
    assert(st->rec.frames == 2 && st->model.spectra == 3);
    board_read(master, got, sizeof got);    /* the next sweep, asked */
    assert(!strcmp(got, "sdr sweep 2404 2484 16 1 128\r"));

    assert(tiku_sdr_app.event(st, &r) == 0 && !st->rec.file);
    assert(strstr(st->saved, "Saved rec.sdrlog: 0:00, 2 spectra, "));
    assert(!strcmp(st->note, st->saved));
    assert(file_has(path, "# TikuSDR recording 3\n# board: c61 (esp32c61)\n"));
    assert(file_has(path, "\n0.000 VIEW range 2425 2449\n"));
    assert(file_has(path, " SPEC 2437 40000000 76 256 "));
    assert(file_has(path, " VIEW range 2396 2492\n"));
    assert(file_has(path, " SPEC 2484 40000000 76 128 "));
    assert(file_has(path, " SWEEP 6\n"));
}

/** @brief Exports while the band shows one sweep: its spectrum as CSV,
 *         the peak recorded at 2426 MHz on its row, and the window below
 *         its toolbar as a PNG of the size it should be. */
static void exports(sdr_t *st, const char *dir)
{
    char csv[512], png[512];
    unsigned char head[24];
    FILE *f;

    snprintf(csv, sizeof csv, "%s/held.csv", dir);
    snprintf(png, sizeof png, "%s/view.png", dir);
    assert(sdr_enabled(st, CMD_EXPORT) && sdr_enabled(st, CMD_PICTURE));
    assert(tiku_sdr_app.pick(st, st->id, CMD_EXPORT) == 0);
    assert(asked_mode == TIKU_APP_PICK_SAVE && st->asking == CMD_EXPORT);
    assert(!strncmp(asked_name, "TikuSDR c61 20", 14) &&
           !strcmp(asked_name + strlen(asked_name) - 4, ".csv"));
    tiku_sdr_app.picked(st, st->id, csv);
    assert(!strncmp(st->note, "Exported held.csv: 1 spectrum, 307 rows, ", 41));
    assert(file_lines(csv) == 308);
    assert(file_has(csv, "time_s,freq_mhz,db\n0.000,2396.00000,"));
    assert(file_has(csv, "\n0.000,2426.00000,105.0\n"));

    assert(tiku_sdr_app.pick(st, st->id, CMD_PICTURE) == 0);
    assert(!strcmp(asked_name + strlen(asked_name) - 4, ".png"));
    tiku_sdr_app.picked(st, st->id, png);
    assert(!strcmp(st->note, "Saved the picture as view.png."));
    assert((f = fopen(png, "rb")) && fread(head, 1, 24, f) == 24);
    fclose(f);
    assert(!memcmp(head, "\x89PNG", 4));
    /* IHDR's size: the instrument alone, from the panel's right to the
     * window's, above the bar at its foot. */
    assert(head[18] * 256 + head[19] == SDR_W - 222);
    assert(head[22] * 256 + head[23] == SDR_H - BAR_H - 4);
    unlink(csv);
    unlink(png);
}

/** @brief A key, as the desktop sends one: its code and its text. */
static int key_in(sdr_t *st, unsigned key, const char *text)
{
    tiku_event_t e = {.type = TIKU_EVENT_KEY_DOWN, .key = key};

    snprintf(e.text, sizeof e.text, "%s", text ? text : "");
    return tiku_sdr_app.event(st, &e);
}

/** @brief A click at (@p x, @p y). */
static void click_at(sdr_t *st, int x, int y)
{
    tiku_event_t e = {.type = TIKU_EVENT_POINTER_DOWN, .button = 1,
                      .x = x, .y = y};

    assert(tiku_sdr_app.event(st, &e) == 0);
    e.type = TIKU_EVENT_POINTER_UP;
    assert(tiku_sdr_app.event(st, &e) == 0);
}

/** @brief A click into field @p i, which selects all of it. */
static void click_field(sdr_t *st, int i)
{
    tiku_rect_t r = sdr_control_rect(st, CMD_FIELD + i);

    click_at(st, r.x + r.w / 2, r.y + r.h / 2);
    assert(editing(st) == i && st->field[i].sel_a == 0 &&
           st->field[i].sel_b == st->field[i].len);
}

/** @brief @p text typed over field @p i, then Return: a click into it,
 *         unless it still has the focus from its last Return, which left
 *         all of it selected too. */
static void type_field(sdr_t *st, int i, const char *text)
{
    if (editing(st) != i) click_field(st, i);
    assert(st->field[i].sel_a == 0 && st->field[i].sel_b == st->field[i].len);
    for (const char *p = text; *p; p++) {
        char c[2] = {*p, '\0'};
        assert(key_in(st, (unsigned char)*p, c) == 0);
    }
    assert(key_in(st, TIKU_KEY_RETURN, NULL) == 0 && editing(st) == i);
}

/** @brief The frequency fields typed in, a board running: Center and Span
 *         keep each other, Start and Stop the other end, or the span when
 *         passed; the board is asked for the view as soon as it is free;
 *         what is no frequency is said; Tab and a press elsewhere apply
 *         what was typed, Escape leaves it, and keys in a field are text. */
static void fields(sdr_t *st, int master, int64_t *now)
{
    sdr_model_t *m = &st->model;
    tiku_rect_t plot, fall;
    char got[256], line[1200];

    type_field(st, SDR_F_CENTER, "2426");           /* Band's 96 MHz */
    assert(m->start == 2378 && m->stop == 2474 && m->sweep);
    assert(!strcmp(st->field[SDR_F_CENTER].text, "2426"));
    type_field(st, SDR_F_SPAN, "2");
    assert(m->start == 2425 && m->stop == 2427 && m->rate == 5);
    say(master, "SWEEP 6" PROMPT);                  /* the one in flight */
    ticks(st, now, 2);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr spec 2426 5 256\r"));
    spec_at(line, sizeof line, 2426, 4000000, 256, 100, 160, 180);
    strcat(line, PROMPT);
    say(master, line);
    ticks(st, now, 3);
    assert(m->fresh && m->db[sdr_model_bin(m, 2426.5)] == 90.0f);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr spec 2426 5 256\r"));

    type_field(st, SDR_F_START, "2400");            /* 27 MHz: swept */
    assert(m->start == 2400 && m->stop == 2427 && m->sweep);
    type_field(st, SDR_F_STOP, "2.492G");
    assert(m->start == 2400 && m->stop == 2492 && m->sweep);
    type_field(st, SDR_F_STOP, "2390");             /* below the start */
    assert(m->start == 2298 && m->stop == 2390);
    type_field(st, SDR_F_CENTER, "abc");
    assert(!strcmp(st->note, "abc is not a frequency.") && m->start == 2298);
    assert(!strcmp(st->field[SDR_F_CENTER].text, "2344"));

    click_field(st, SDR_F_SPAN);                    /* 'b' is text here */
    assert(key_in(st, 'b', "b") == 0 && !is_band(m));
    assert(!strcmp(st->field[SDR_F_SPAN].text, "b"));
    assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0 && editing(st) < 0);
    assert(m->stop - m->start == 92);

    click_field(st, SDR_F_CENTER);
    assert(key_in(st, '2', "2") == 0 && key_in(st, '4', "4") == 0);
    assert(key_in(st, '4', "4") == 0 && key_in(st, '4', "4") == 0);
    assert(key_in(st, TIKU_KEY_TAB, NULL) == 0 && editing(st) == SDR_F_SPAN);
    assert(m->start == 2398 && m->stop == 2490);
    assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0 && editing(st) < 0);
    click_field(st, SDR_F_CENTER);
    assert(key_in(st, '2', "2") == 0 && key_in(st, '4', "4") == 0);
    assert(key_in(st, '0', "0") == 0 && key_in(st, '0', "0") == 0);
    sdr_layout(st, &plot, &fall);
    click_at(st, plot.x + 10, plot.y + 10);         /* a press elsewhere */
    assert(editing(st) < 0 && m->start == 2354 && m->stop == 2446);

    show(st, SDR_BAND_START, SDR_BAND_STOP);
    assert(is_band(m) && !strcmp(sdr_command(m, line, sizeof line),
                                 "sdr sweep 2404 2484 16 1 128"));
}

/** @brief The recording played back: the Open panel starts where it was
 *         saved, Pause holds the clock, the view is the recording's and
 *         not the Tune menu's, and the end is said. */
static void replay(sdr_t *st, int64_t *now, const char *dir)
{
    char path[512];

    snprintf(path, sizeof path, "%s/rec.sdrlog", dir);
    assert(sdr_enabled(st, CMD_REPLAY) && !sdr_enabled(st, CMD_RECORD));
    assert(tiku_sdr_app.pick(st, st->id, CMD_REPLAY) == 0);
    assert(asked_mode == TIKU_APP_PICK_LOCAL_OPEN &&
           !strcmp(asked_start, dir));
    tiku_sdr_app.picked(st, st->id, path);
    assert(st->play.file && st->play.total > 0.0);
    assert(!strncmp(st->note, "Playing rec.sdrlog (c61, 20", 27));
    assert(!sdr_enabled(st, CMD_LIVE) && sdr_enabled(st, CMD_REPLAY));

    assert(tiku_sdr_app.pick(st, st->id, CMD_PAUSE) == 0 && st->paused);
    ticks(st, now, 10);
    assert(st->play.clock == 0 && st->model.spectra == 0);
    assert(tiku_sdr_app.pick(st, st->id, CMD_TUNE + 26) == 0);
    assert(st->model.tune == 2437 && sdr_model_is_live(&st->model));
    assert(tiku_sdr_app.pick(st, st->id, CMD_PAUSE) == 0 && !st->paused);
    ticks(st, now, 40);
    assert(!st->play.file && is_band(&st->model));
    assert(editing(st) < 0);                 /* EOF must not focus a text field */
    assert(st->model.spectra == 2);
    assert(!strcmp(st->note, "End of rec.sdrlog: 0:00, 2 spectra."));
    assert(sdr_enabled(st, CMD_LIVE) && !strcmp(st->shown, path));

    /* Its CSV is the whole recording, converted over ticks: one live
     * spectrum of 153 bins (24 MHz) and one sweep of 307. */
    snprintf(path, sizeof path, "%s/rec.csv", dir);
    assert(tiku_sdr_app.pick(st, st->id, CMD_EXPORT) == 0);
    assert(!strcmp(asked_name, "rec.csv"));
    tiku_sdr_app.picked(st, st->id, path);
    assert(st->csv.in && !strncmp(st->note, "Exporting rec.csv", 17));
    assert(!sdr_enabled(st, CMD_EXPORT));
    ticks(st, now, 3);
    assert(!st->csv.in);
    assert(!strncmp(st->note, "Exported rec.csv: 2 spectra, 460 rows, ", 39));
    assert(file_lines(path) == 461);
    assert(file_has(path, ",2437.00000,") && file_has(path, ",2396.00000,"));
    unlink(path);
    /* Tuned, the screen is no longer the recording's. */
    assert(tiku_sdr_app.pick(st, st->id, CMD_TUNE + 26) == 0);
    assert(!st->shown[0] && !sdr_enabled(st, CMD_EXPORT));
}

/** @brief A recording double-clicked in Tracker: TikuSDR starts with it
 *         and plays it, needing no board and borrowing none connected
 *         meanwhile; the desktop's current device is followed only to an
 *         ESP32-C61. */
static void opened_with(const tiku_app_services_t *services, const char *dir)
{
    tiku_app_services_t with = *services;
    char path[512];
    void *state = NULL;
    sdr_t *st;
    int64_t now = 0;
    int before = released;

    snprintf(path, sizeof path, "%s/rec.sdrlog", dir);
    with.startup_document = path;
    with.board_names = names_told;
    with.board_mcu = mcu_named;
    with.current_device = current_named;
    told = "";                              /* no board at all: none needed */
    assert(tiku_sdr_app.start(&state, &with) == 0);
    st = state;
    assert(st->play.file && !strcmp(st->shown, path));
    assert(!strncmp(st->note, "Playing rec.sdrlog (c61, 20", 27));
    ticks(st, &now, 1);
    assert(!st->looking && !st->alert.open);
    /* No radio: Connect is offered greyed, and asked anyway it says so in
     * the status line, the recording left on screen. */
    assert(offered(CMD_CONNECT) == 0);
    assert(tiku_sdr_app.pick(st, st->id, CMD_CONNECT) == 0);
    assert(!st->alert.open && st->play.file && released == before &&
           !strcmp(st->note, "No software-defined radio is connected."));
    told = "esp32-c61\nesp32-c61-2\nnrf54l15\n";
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_CURRENT, "nrf54l15");
    assert(!strcmp(st->board, "esp32-c61"));
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_CURRENT, "esp32-c61-2");
    assert(!strcmp(st->board, "esp32-c61-2"));
    assert(!strcmp(last_menus.menu[5].title, "Device") &&
           last_menus.menu[5].nitem == 2 && last_menus.menu[5].item[1].marked &&
           last_menus.menu[5].item[0].enabled);
    ticks(st, &now, 20);
    assert(st->state == SDR_IDLE && released == before);
    assert(offered(CMD_CONNECT) == 1);      /* there now, for the asking */
    tiku_sdr_app.stop(st);
    told = NULL;
}

/** @brief What is not a recording, a Save answer come too late, a long
 *         silence cut short, and Close Recording. */
static void odd_files(sdr_t *st, int64_t *now, const char *dir)
{
    char junk[512], gap[512], line[1200];
    FILE *f;

    snprintf(junk, sizeof junk, "%s/notes.txt", dir);
    assert((f = fopen(junk, "w")) && fputs("shopping list\n", f) >= 0);
    fclose(f);
    assert(tiku_sdr_app.pick(st, st->id, CMD_REPLAY) == 0);
    tiku_sdr_app.picked(st, st->id, junk);
    assert(!st->play.file);
    assert(!strcmp(st->note, "notes.txt is not a TikuSDR recording."));
    st->asking = CMD_RECORD;
    tiku_sdr_app.picked(st, st->id, junk);
    assert(!st->rec.file && strstr(st->note, "Nothing was recorded"));
    assert(file_has(junk, "shopping list"));
    /* A CSV asked of what is not a recording is not begun. */
    snprintf(st->shown, sizeof st->shown, "%s", junk);
    snprintf(line, sizeof line, "%s/never.csv", dir);
    st->asking = CMD_EXPORT;
    tiku_sdr_app.picked(st, st->id, line);
    assert(!st->csv.in && access(line, F_OK) != 0);
    assert(!strcmp(st->note, "notes.txt is not a TikuSDR recording."));
    st->shown[0] = '\0';

    snprintf(gap, sizeof gap, "%s/gap.sdrlog", dir);
    assert((f = fopen(gap, "w")));
    fputs("# TikuSDR recording 1\n# board: c61 (esp32c61)\n", f);
    fputs("0.000 VIEW live 2426\n", f);
    spec_line(line, sizeof line, 2426, 256, 100, 128, 180);
    fprintf(f, "0.100 %s\n100.000 %s\n", line, line);
    fclose(f);
    assert(tiku_sdr_app.pick(st, st->id, CMD_REPLAY) == 0);
    tiku_sdr_app.picked(st, st->id, gap);
    assert(st->play.file && st->play.total == 100.0);
    ticks(st, now, 4);                      /* the first spectrum */
    assert(st->model.spectra == 1 && st->model.tune == 2426);
    /* Version 1: Live was 40 MHz in one spectrum, and plays so. */
    assert(!st->model.sweep && st->model.stop - st->model.start == SDR_ONE_V1);
    ticks(st, now, 12);                     /* 99.9 s of silence, cut */
    assert(st->model.spectra == 2 && !st->play.file);
    assert(st->model.one_max == SDR_LIVE_SPAN);     /* the board's again */

    assert(tiku_sdr_app.pick(st, st->id, CMD_REPLAY) == 0);
    tiku_sdr_app.picked(st, st->id, gap);
    assert(st->play.file);
    assert(tiku_sdr_app.pick(st, st->id, CMD_REPLAY) == 0);
    assert(!st->play.file && !strcmp(st->note, "Closed gap.sdrlog."));
    unlink(junk);
    unlink(gap);
}

/** @brief A press on alert button @p button, released @p off pixels away. */
static int click_alert(sdr_t *st, int button, int off)
{
    tiku_rect_t f = sdr_alert_rect(st);
    int bx, by, bw, bh, done;
    tiku_event_t e = {.type = TIKU_EVENT_POINTER_DOWN, .button = 1};

    tiku_alert_button_rect(&st->alert, button, f.w, f.h, &bx, &by, &bw, &bh);
    e.x = f.x + bx + bw / 2;
    e.y = f.y + by + bh / 2;
    assert(tiku_sdr_app.event(st, &e) == 0);
    e.type = TIKU_EVENT_POINTER_MOVE;
    e.y += off;
    assert(tiku_sdr_app.event(st, &e) == 0);
    e.type = TIKU_EVENT_POINTER_UP;
    done = tiku_sdr_app.event(st, &e);
    return done;
}

/** @brief The splash first and alone, its status moving on, nothing begun
 *         under it; the window as it leaves, on its own or sent by a key
 *         or a click; About TikuSDR, one of it, put away by a click or a
 *         key; a recording from Tracker opening the window at once. */
static void splash_tests(const tiku_app_services_t *services)
{
    tiku_app_services_t with = *services;
    tiku_event_t click = {.type = TIKU_EVENT_POINTER_DOWN, .button = 1,
                          .x = 40, .y = 40};
    tiku_event_t ret = {.type = TIKU_EVENT_KEY_DOWN, .key = TIKU_KEY_RETURN};
    void *state = NULL;
    sdr_t *st;
    int64_t now = 0;
    int was = menus_seen, before = released, stood;

    cards = abouts = card_frames = raised = placed_as = 0;
    assert(tiku_sdr_app.start(&state, services) == 0);
    st = state;
    assert(cards == 1 && st->splash_id == 8 && !st->id && card_frames == 1 &&
           placed_as == TIKU_APP_PLACE_ANNOUNCE && menus_seen == was);
    assert(st->splash->px[60 * SDR_SPLASH_W + 280] != TIKU_C_DOC);  /* art */
    ticks(st, &now, 20);                /* 1.2 s: a stage on, nothing begun */
    assert(st->splash && !st->id && card_frames == 2 && st->splash_stage == 1);
    assert(st->looking && released == before && menus_seen == was);
    ticks(st, &now, 24);                /* past 2.5 s: gone on its own */
    assert(!st->splash && shut == 8 && st->id == 7 && menus_seen > was);
    assert(!strcmp(last_menus.menu[0].item[0].label, "About TikuSDR") &&
           last_menus.menu[0].item[1].separator);
    ticks(st, &now, 1);                 /* and then the board is looked at */
    assert(!st->looking && released == before + 1);
    assert(tiku_sdr_app.pick(st, st->id, CMD_ABOUT) == 0);
    assert(abouts == 1 && st->about && st->about_id == 9 &&
           placed_as == TIKU_APP_PLACE_ANNOUNCE);
    assert(tiku_sdr_app.pick(st, st->id, CMD_ABOUT) == 0);
    assert(abouts == 1 && raised == 1);     /* forward, not a second one */
    assert(tiku_sdr_app.event_in(st, 9, &ret) == 0);
    assert(!st->about && shut == 9 && !st->about_id);
    assert(tiku_sdr_app.pick(st, st->id, CMD_ABOUT) == 0 && abouts == 2);
    assert(tiku_sdr_app.event_in(st, 9, &click) == 0 && !st->about);
    tiku_sdr_app.stop(st);

    assert(tiku_sdr_app.start(&state, services) == 0);  /* a click: gone */
    st = state;
    stood = card_frames;
    assert(tiku_sdr_app.event_in(st, 8, &click) == 0);
    assert(!st->splash && st->id == 7 && card_frames == stood);
    tiku_sdr_app.closed(st, 7);         /* the runtime took the window */
    assert(!st->id);
    tiku_sdr_app.stop(st);

    with.startup_document = "/nonexistent/x.sdrlog";    /* from Tracker */
    assert(tiku_sdr_app.start(&state, &with) == 0);
    st = state;
    assert(!st->splash && st->id == 7 && cards == 2);
    tiku_sdr_app.stop(st);
    released = before;
}

/** @brief No ESP32-C61 among the boards: nothing said until the desktop
 *         has said which boards it has, then an alert with the stop icon
 *         and one button over a toolbar with no Connect; only Quit works
 *         under it, and OK, by hand, Return or Escape, ends TikuSDR, a
 *         press taken off OK answering nothing; a radio connected while it
 *         is up is borrowed, the alert gone. */
static void no_esp32(const tiku_app_services_t *services)
{
    tiku_app_services_t without = *services;
    tiku_event_t ret = {.type = TIKU_EVENT_KEY_DOWN, .key = TIKU_KEY_RETURN};
    tiku_event_t esc = {.type = TIKU_EVENT_KEY_DOWN, .key = TIKU_KEY_ESCAPE};
    sdr_t *st;
    int64_t now = 0;
    int before = released;

    assert(receiver_part("ESP32-C61") && receiver_part("esp32c61"));
    assert(receiver_part("esp32-c61-ttyUSB1") && receiver_part("ESP32_C61"));
    assert(receiver_part("ESP32-C5") == 5 && receiver_part("esp32c5") == 5);
    assert(receiver_part("esp32-c5-devkitc1") == 5 && receiver_part("ESP32_C5") == 5);
    assert(!receiver_part("ESP32-C50") && !receiver_part("ESP32-C610"));
    assert(!receiver_part("ESP32-C6") && !receiver_part("nRF54L15"));
    assert(!receiver_part("") && !receiver_part("ESP32"));
    assert(listed("a\nb\n", "b") && listed("a\nb", "b") && !listed("ab\n", "a"));
    assert(!listed("a\n", "") && !listed("", "a"));

    without.board_names = names_told;
    without.board_mcu = mcu_named;
    without.current_device = current_named;
    told = NULL;                    /* just started, out of process */
    st = started(&without);
    ticks(st, &now, 2);
    assert(st->looking && !st->alert.open && !st->note[0]);
    told = "nrf54l15\n";            /* said: a board, but not one with it */
    ticks(st, &now, 1);
    assert(!st->looking && st->alert.open && st->alert.kind == TIKU_ALERT_STOP);
    assert(!strncmp(st->alert.text, "No software-defined radio detected. ",
                    36));
    assert(strstr(st->alert.text, "supports ESP32-C5 and ESP32-C61 receivers. ") &&
           strstr(st->alert.text, "through the Devices menu."));
    assert(st->alert.nbutton == 1 && !strcmp(st->alert.button[0], "OK") &&
           st->alert.dflt == 0 && st->alert.cancel == 0);
    assert(!st->names[0] && !st->board[0] && released == before);
    assert(offered(CMD_CONNECT) == 0 && offered(CMD_REPLAY) == 0 &&
           offered(CMD_QUIT) == 1 && !sdr_enabled(st, CMD_LIVE));
    assert(!strcmp(last_menus.menu[last_menus.nmenu - 1].title, "Tune"));
    assert(tiku_sdr_app.pick(st, st->id, CMD_LIVE) == 0 &&
           sdr_model_is_live(&st->model) && st->alert.open);
    assert(tiku_sdr_app.pick(st, st->id, CMD_CONNECT) == 0 &&
           released == before && st->alert.open);
    sdr_paint(st);
    assert(tiku_surface_png(st->surface, "build/tests/test_sdr_alert.png") == 0 ||
           tiku_surface_png(st->surface, "test_sdr_alert.png") == 0);
    {
        /* The stop icon on the alert's stripe: red beside its cross. */
        tiku_rect_t f = sdr_alert_rect(st);
        assert(tiku_peek(st->surface, f.x + 3 + 26 - 10, f.y + 36) ==
               TIKU_C_DANGER);
    }
    /* Under the alert nothing in the panel works: Pause first, then the
     * sections, every control inside the panel and above the bar, the
     * lists filled. */
    assert(st->dialog.count > 10 &&
           st->dialog.control[0].id == CMD_PAUSE &&
           st->dialog.focus == TIKU_DIALOG_NONE);
    for (int i = 0; i < st->dialog.count; i++) {
        const tiku_dialog_control_t *c = &st->dialog.control[i];
        int bar = c->id == CMD_PAUSE || c->id == CMD_RECORD || c->id == CMD_CONNECT;
        assert(!c->enabled);
        assert(c->rect.x >= 8 && c->rect.x + c->rect.w <= (bar ? 240 : 208));
        assert(bar ? c->rect.y > st->h - BAR_H
                   : c->rect.y + c->rect.h < st->h - BAR_H);
    }
    for (int c = 0; c < SDR_CHOICES; c++)
        assert(!st->choice[c].enabled && st->choice[c].count >= 3);

    /* Every answer is OK, and OK ends TikuSDR; a press taken off it does
     * not.  The alert stays up behind each, the client ending the app. */
    assert(tiku_sdr_app.event(st, &ret) == 1 && st->alert.open);
    assert(tiku_sdr_app.event(st, &esc) == 1 && st->alert.open);
    assert(click_alert(st, 0, 60) == 0 && st->alert.open);  /* taken back */
    assert(click_alert(st, 0, 0) == 1);                     /* OK */

    /* One connected through Devices while it is up: borrowed by itself. */
    told = "esp32-c61\nnrf54l15\n";
    ticks(st, &now, 1);
    assert(!st->alert.open && !strcmp(st->names, "esp32-c61\n") &&
           !strcmp(st->board, "esp32-c61"));
    assert(st->state == SDR_RELEASING && released == before + 1 &&
           !strcmp(lent, "esp32-c61"));
    tiku_sdr_app.stop(st);

    /* Two connected while it is up: the desktop's current device is the
     * one borrowed, and the Device menu lists the two, the nRF never. */
    told = "nrf54l15\n";
    st = started(&without);
    ticks(st, &now, 1);
    assert(st->alert.open && released == before + 1);
    told = "esp32-c61\nesp32-c61-2\nnrf54l15\n";
    current = "esp32-c61-2";
    ticks(st, &now, 1);
    assert(!st->alert.open && st->state == SDR_RELEASING &&
           !strcmp(lent, "esp32-c61-2") && released == before + 2);
    assert(!strcmp(last_menus.menu[5].title, "Device") &&
           last_menus.menu[5].nitem == 2 && last_menus.menu[5].item[1].marked);
    tiku_sdr_app.stop(st);
    told = "esp32-c5\nesp32-c61\nnrf54l15\n";
    current = "esp32-c5";
    st = started(&without);
    ticks(st, &now, 1);
    assert(st->state == SDR_RELEASING && !strcmp(lent, "esp32-c5"));
    assert(!strcmp(st->names, "esp32-c5\nesp32-c61\n"));
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_RELEASED, "esp32-c5");
    assert(st->state == SDR_OPENING && control_calls == 1);
    assert(control_bits == (TIOCM_DTR | TIOCM_RTS));
    tiku_sdr_app.stop(st);
    control_fail = 1;
    st = started(&without);
    ticks(st, &now, 1);
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_RELEASED, "esp32-c5");
    assert(st->state == SDR_RECLAIMING && st->fd < 0);
    assert(control_calls == 2);
    tiku_sdr_app.stop(st);
    control_fail = 0;
    current = "";
    told = NULL;
}

/** @brief The pointer at (@p x, @p y): @p type, the first button. */
static void pointer_at(sdr_t *st, int type, int x, int y)
{
    tiku_event_t e = {.type = type, .button = 1, .x = x, .y = y};

    assert(tiku_sdr_app.event(st, &e) == 0);
}

/** @brief The plot column over bin @p b of the trace. */
static int column(sdr_t *st, int b)
{
    tiku_rect_t plot, fall;

    sdr_layout(st, &plot, &fall);
    return plot.x + (2 * b + 1) * plot.w / (2 * st->model.n);
}

/** @brief The middle of toolbar control @p id. */
static void click_control(sdr_t *st, int id)
{
    sdr_controls(st);
    for (int i = 0; i < st->dialog.count; i++) {
        tiku_rect_t r = st->dialog.control[i].rect;
        if (st->dialog.control[i].id != id) continue;
        click_at(st, r.x + r.w / 2, r.y + r.h / 2);
        return;
    }
    assert(0);
}

/** @brief List @p c opened by a press and moved @p down rows by key, then
 *         Return: what it says is chosen. */
static void choose(sdr_t *st, int c, int down)
{
    tiku_rect_t r = sdr_control_rect(st, CMD_CHOICE + c);

    click_at(st, r.x + 10, r.y + r.h / 2);
    assert(st->choice[c].open);
    for (int i = 0; i < down; i++) assert(key_in(st, TIKU_KEY_DOWN, NULL) == 0);
    assert(key_in(st, TIKU_KEY_RETURN, NULL) == 0 && !st->choice[c].open);
}

/** @brief The window with no board.  Traces: types from the lists or the
 *         menu, the count typed, every level under the pointer.  Markers:
 *         out on the highest peak, Next Peak, a drag let go on a peak,
 *         another from the list, a press near one, a frequency typed,
 *         Delete, All Off, To Center.  Display: the spectrogram off.  In a
 *         sweep, markers take a press instead of tuning. */
static void navigation_tests(const tiku_app_services_t *services, const char *dir)
{
    char path[512], line[1200];
    snprintf(path, sizeof path, "%s/navigation.sdrlog", dir);
    FILE *f = fopen(path, "w");
    assert(f);
    fputs("# TikuSDR recording 2\n0 VIEW range 2425 2449\n", f);
    spec_line(line, sizeof line, 2437, 256, 100, 140, 190);
    fprintf(f, "0.1 %s\n4 VIEW range 2436 2438\n", line);
    spec_at(line, sizeof line, 2437, 4000000, 256, 100, 140, 190);
    fprintf(f, "4.1 %s\n4.2 %s\n", line, line);
    for (int i = 0; i < 130; i++) fprintf(f, "%d %s\n", 10 + i, line);
    assert(!fclose(f));
    sdr_t *st = started(services);
    st->looking = 0;
    assert(!sdr_play_start(st, path));
    st->play.skip_gaps = 0;
    sdr_play_seek(st, 4.1);
    sdr_play_tick(st);
    assert(!st->play.seeking && st->paused && st->model.spectra == 2);
    assert(st->model.start == 2436 && st->model.rate == 5);
    assert(!sdr_enabled(st, CMD_ZOOM_IN));
    st->model.wf_selected = 0;
    double recorded_start = st->model.start;
    sdr_zoom(st, 0.5, 0.5);
    assert(st->model.start == recorded_start);
    sdr_play_step(st);
    sdr_play_tick(st);
    assert(!st->play.stepping && st->model.spectra == 3 && st->paused);
    assert(st->model.wf_selected == 1);
    int64_t at = st->play.clock;
    st->now += 2000000;
    sdr_play_tick(st);
    assert(st->play.clock == at && st->model.spectra == 3);
    sdr_play_seek(st, 110);
    sdr_play_tick(st);
    assert(st->play.seeking);              /* bounded work, not a blocking scan */
    sdr_play_tick(st);
    assert(!st->play.seeking && st->play.clock == 110000000);
    sdr_play_seek(st, 0);
    sdr_play_tick(st);
    assert(st->model.spectra == 0 && st->model.start == 2425);
    st->play.speed = 2;
    st->paused = 0;
    st->now += 50000;
    sdr_play_tick(st);
    assert(st->play.clock == 100000 && st->model.spectra == 1);
    sdr_play_seek(st, 1e6);                 /* seek beyond EOF is clamped */
    for (int i = 0; i < 4; i++) sdr_play_tick(st);
    assert(!st->play.seeking && st->play.clock == 139000000);
    st->paused = 0;
    sdr_play_tick(st);
    assert(!st->play.file);
    assert(sdr_enabled(st, CMD_REWIND));
    sdr_play_seek(st, 4.1);                 /* reopen and seek after EOF */
    sdr_play_tick(st);
    assert(st->play.file && st->model.spectra == 2);
    sdr_play_seek(st, NAN);
    assert(!st->play.seeking);
    sdr_play_stop(st);
    tiku_sdr_app.stop(st);
    unlink(path);
}

/** @brief Exercise acknowledged bursts and refusal paths through the serial link. */
static void transmit_tests(sdr_t *st, int master, int64_t *now, const char *dir)
{
    char got[256], path[1024], response[128];
    st->paused = 1;
    say(master, PROMPT); ticks(st, now, 1);
    assert(!st->pending && !sdr_enabled(st, CMD_TX_SEND));
    assert(!sdr_tx_request(st));
    assert(tiku_sdr_app.pick(st, st->id, CMD_TX_CAPS) == 0);
    ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx info\r"));
    say(master, "TXCAP 0" PROMPT); ticks(st, now, 1);
    assert(st->tx.known == -1 && !sdr_tx_request(st));
    const char *caps[] = {
        "TXCAP 1 80000000 16128 256 1001 2412 2462 5 8",
        "TXCAP 1 80000000 16128 256 1000 2412 2462 5 9",
        "TXCAP 1 80000000 16128 256 1000 2412 2462 5 8 trailing",
        "TXCAP 1 80000000 16128 256 1000 2412 2462 5 8"
    };
    for (unsigned n = 0; n < sizeof caps / sizeof *caps; n++) {
        st->tx.queued = 1; ticks(st, now, 1); board_read(master, got, sizeof got);
        snprintf(response, sizeof response, "%s%s", caps[n], PROMPT);
        say(master, response); ticks(st, now, 1);
        assert(st->tx.known == (n == 3 ? 1 : -1));
    }
    assert(!st->pending && !sdr_tx_busy(st) && sdr_enabled(st, CMD_TX_SEND));
    st->tx.mhz = 5180;
    assert(!sdr_tx_request(st));
    st->tx.mhz = 2437;
    st->tx.queued = 1; ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "TXCAP 1 80000000 16128 256 1000 2412 2462 5 8\r\n"
                "TXBANDS 1 3 2412 2462 5 5180 5240 20 5745 5825 20" PROMPT);
    ticks(st, now, 1);
    st->tx.mhz = 5180;
    assert(sdr_tx_request(st));
    st->tx.queued = 0;
    st->tx.mhz = 2437;
    assert(st->tx.band_count == 3 && sdr_enabled(st, CMD_TX_BAND));
    {
        const char *bad_bands[] = {
            "TXBANDS 2 1 2412 2462 5", "TXBANDS 1 0", "TXBANDS 1 4 2412 2462 5",
            "TXBANDS 1 2 2412 2462 5 5180 5240", "TXBANDS 1 1 2412 2462 5 trailing",
            "TXBANDS 1 1 2412 2462 0", "TXBANDS 1 1 2400 2500 5",
            "TXBANDS 1 2 2412 2462 5 2440 2480 20",
            "TXBANDS 1 2 2412 2462 5 2500 5180 20",
            "TXBANDS 1 2 2412 2462 5 5180 5241 20",
            "TXBANDS 1 2 2412 2462 5 -5180 5240 20",
            "TXBANDS 1 2 2412 2462 5 4294972476 5240 20"
        };
        sdr_t *probe = malloc(sizeof *probe); assert(probe);
        for (unsigned n = 0; n < sizeof bad_bands / sizeof *bad_bands; n++) {
            *probe = *st; probe->tx.phase = TX_CAPS;
            probe->tx.answered = probe->tx.failed = probe->tx.bands_seen = 0;
            sdr_tx_line(probe, caps[3]); sdr_tx_line(probe, bad_bands[n]);
            sdr_tx_prompt(probe);
            assert(probe->tx.known == -1 && !sdr_tx_request(probe));
        }
        *probe = *st; probe->tx.phase = TX_CAPS;
        probe->tx.answered = probe->tx.failed = probe->tx.bands_seen = 0;
        sdr_tx_line(probe, caps[3]);
        sdr_tx_line(probe, "TXBANDS 1 1 2412 2462 5"); sdr_tx_prompt(probe);
        assert(probe->tx.known == 1 && !sdr_tx_frequency(probe, 5180) &&
               !sdr_enabled(probe, CMD_TX_BAND));
        free(probe);
    }
    {
        unsigned collapsed = st->collapsed;
        st->collapsed = ((1u << SDR_SECTIONS) - 1u) & ~(1u << SDR_S_TX);
        sdr_controls(st); sdr_paint(st);
        assert(sdr_control_rect(st, CMD_TX_SEND).h > 0);
        assert(tiku_surface_png(st->surface, "build/tests/test_sdr_transmit.png") == 0);
        assert(tiku_sdr_app.pick(st, st->id, CMD_TX_BAND) == 0 && st->tx.mhz == 5180);
        type_field(st, SDR_F_TX_FREQ, "5220"); assert(st->tx.mhz == 5220);
        type_field(st, SDR_F_TX_FREQ, "5181"); assert(st->tx.mhz == 5220);
        assert(tiku_sdr_app.pick(st, st->id, CMD_TX_BAND) == 0 && st->tx.mhz == 5745);
        sdr_controls(st); sdr_paint(st);
        assert(tiku_surface_png(st->surface, "build/tests/test_sdr_transmit_5ghz.png") == 0);
        assert(tiku_sdr_app.pick(st, st->id, CMD_TX_BAND) == 0 && st->tx.mhz == 2412);
        st->tx.mhz = 2437;
        st->collapsed = collapsed;
    }
    st->trigger.armed = 1; assert(!sdr_tx_request(st)); st->trigger.armed = 0;
    st->tx.ms = 1001; assert(!sdr_tx_request(st)); st->tx.ms = 100;
    st->tx.mhz = 2438; assert(!sdr_tx_request(st)); st->tx.mhz = 2437;
    assert(sdr_tx_request(st) && !sdr_tx_request(st));
    ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr stop\r") && !sdr_enabled(st, CMD_RECORD));
    say(master, "SDR stopped" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx tone 16 64\r"));
    say(master, "TX load 1024 1024" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx send 2437 100\r"));
    say(master, "TX active 2437 80000000 1024 100\r\nTX done 0 100000 80000000 1024" PROMPT);
    ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx clear\r"));
    say(master, "TX cleared" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr start\r"));
    say(master, "SDR ready" PROMPT); ticks(st, now, 1);
    assert(!sdr_tx_busy(st) && strstr(st->note, "Burst complete"));
    /* A prompt without a load acknowledgment must lead directly to cleanup. */
    assert(sdr_tx_request(st)); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR stopped" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "TX load 0 1024" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx clear\r") && st->tx.failed);
    say(master, "TX cleared" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR ready" PROMPT); ticks(st, now, 1);
    snprintf(path, sizeof path, "%s/upload.iq10", dir);
    FILE *f = fopen(path, "wb"); assert(f);
    for (unsigned n = 0; n < 256; n++) { unsigned char v[4] = {64, 0, 1, 0}; assert(fwrite(v, 1, 4, f) == 4); }
    assert(!fclose(f) && !sdr_tx_file(st, path) && st->tx.words == 256);
    assert(!st->pending && !sdr_tx_busy(st));
    assert(sdr_tx_request(st)); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR stopped" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx begin 256\r"));
    say(master, "TX load 0 256" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strncmp(got, "sdr tx put 0 00010040", strlen("sdr tx put 0 00010040")) && strlen(got) < 96);
    for (unsigned offset = 8; offset <= 256; offset += 8) {
        snprintf(response, sizeof response, "TX load %u 256%s", offset, PROMPT);
        say(master, response); ticks(st, now, 1); board_read(master, got, sizeof got);
        if (offset < 256) {
            snprintf(response, sizeof response, "sdr tx put %u ", offset);
            assert(!strncmp(got, response, strlen(response)) && strlen(got) < 96);
        } else { assert(!strcmp(got, "sdr tx send 2437 100\r")); }
    }
    say(master, "TX done 0 100000 80000000 256" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx clear\r"));
    say(master, "TX cleared" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR ready" PROMPT); ticks(st, now, 1);
    f = fopen(path, "r+b"); assert(f); assert(fputc(0xff, f) != EOF);
    assert(!fseek(f, 3, SEEK_SET) && fputc(0xff, f) != EOF && !fclose(f));
    uint32_t *prior = st->tx.samples;
    assert(sdr_tx_file(st, path) == -1 && st->tx.samples == prior && !st->pending);
    assert(sdr_tx_request(st)); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR stopped" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "TX load 0 256" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    sdr_tx_cancel(st);
    say(master, "TX load 8 256" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx clear\r"));
    say(master, "TX cleared" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR ready" PROMPT); ticks(st, now, 1);
    assert(strstr(st->note, "canceled") && !sdr_tx_busy(st));
    {
        sdr_t *failed = malloc(sizeof *failed); assert(failed); *failed = *st;
        failed->tx.phase = TX_CLEAR; failed->tx.answered = 0;
        sdr_tx_prompt(failed);
        assert(failed->paused && failed->tx.known == -2 &&
               !sdr_tx_request(failed) && !sdr_enabled(failed, CMD_TX_CAPS));
        free(failed);
    }
    {
        sdr_t *timed = malloc(sizeof *timed); assert(timed); *timed = *st;
        tiku_app_services_t sv = *st->services; sv.board_reclaim = NULL;
        timed->services = &sv; timed->fd = dup(st->fd); assert(timed->fd >= 0);
        timed->tx.phase = TX_PUT; timed->pending = 1;
        timed->now = timed->sent_at + ANSWER_US + 1;
        deadlines(timed); board_read(master, got, sizeof got);
        assert(strstr(got, "sdr tx clear\rsdr stop\r") && timed->fd < 0 && !sdr_tx_busy(timed));
        free(timed);
    }
    assert(!sdr_tx_file(st, NULL) && !st->tx.samples);
    assert(!unlink(path));
    st->tx.mhz = 5825;
    assert(sdr_tx_request(st)); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr stop\r"));
    say(master, "SDR stopped" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx tone 16 64\r"));
    say(master, "TX load 1024 1024" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx send 5825 100\r"));
    say(master, "TX active 5825 80000000 1024 100\r\nTX done 0 100000 80000000 1024" PROMPT);
    ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr tx clear\r"));
    say(master, "TX cleared" PROMPT); ticks(st, now, 1); board_read(master, got, sizeof got);
    say(master, "SDR ready" PROMPT); ticks(st, now, 1);
    assert(!sdr_tx_busy(st) && !st->tx.failed);
    st->paused = 0; ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strncmp(got, "sdr spec ", 9));
}

static void gain_tests(sdr_t *st, int master, int64_t *now)
{
    char got[256];
    st->paused = 1;
    assert(!sdr_gain_request(st, 50));       /* query support before changing it */
    assert(sdr_gain_request(st, -2));
    ticks(st, now, 1);
    assert(st->gain_queued && !st->gain_inflight); /* a spectrum is pending */
    say(master, PROMPT);
    ticks(st, now, 2);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr gain\r") && st->gain_inflight);
    say(master, "SDR gain 60" PROMPT);
    ticks(st, now, 2);
    assert(st->gain_known == 1 && st->gain_value == 60 && !st->gain_inflight);
    assert(!sdr_gain_request(st, 256));
    assert(sdr_gain_request(st, 42));
    ticks(st, now, 1);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr gain 42\r"));
    assert(!sdr_gain_request(st, 43));       /* one command at a time */
    say(master, "SDR gain 42" PROMPT);
    ticks(st, now, 2);
    assert(st->gain_value == 42 && !st->model.fresh);
    assert(sdr_gain_request(st, -1));
    ticks(st, now, 1);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr gain auto\r"));
    say(master, "SDR gain auto" PROMPT);
    ticks(st, now, 2);
    assert(st->gain_value == -1 && st->gain_known == 1);
    assert(sdr_gain_request(st, -2));
    ticks(st, now, 1);
    board_read(master, got, sizeof got);
    say(master, "Unknown command" PROMPT);
    ticks(st, now, 2);
    assert(st->gain_known == -1 && !sdr_enabled(st, CMD_GAIN_AUTO));
    assert(strstr(st->note, "did not confirm"));
    assert(sdr_gain_request(st, -2));        /* a failed query can be retried */
    ticks(st, now, 1);
    board_read(master, got, sizeof got);
    say(master, "SDR gain 60" PROMPT);
    ticks(st, now, 2);
    assert(st->gain_known == 1);
    /* A legacy/failed capabilities reply must not leave hidden overrides. */
    st->model.fft_override = 64;
    st->caps_queued = 1;
    ticks(st, now, 1); board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr info\r"));
    say(master, "Unknown command" PROMPT);
    ticks(st, now, 2);
    assert(st->caps_known == -1 && !st->model.fft_override &&
           !sdr_enabled(st, CMD_FFT) && sdr_acquisition_valid(st));
    st->paused = 0;
    ticks(st, now, 1);
    board_read(master, got, sizeof got);
    assert(strstr(got, "sdr spec "));
}

static void plot_navigation_tests(const tiku_app_services_t *services)
{
    sdr_t *st = started(services);
    sdr_model_t *m = &st->model;
    tiku_rect_t plot, fall;
    tiku_event_t e = {.type = TIKU_EVENT_WHEEL, .dy = -1};
    sdr_layout(st, &plot, &fall);
    double start = m->start, stop = m->stop;
    e.x = plot.x + plot.w / 4; e.y = plot.y + 30;
    double fraction = (double)(e.x - plot.x) / plot.w;
    double anchor = start + fraction * (stop - start);
    assert(!tiku_sdr_app.event(st, &e));
    assert(fabs((m->stop - m->start) - 19.2) < 0.002);
    assert(fabs(m->start + fraction * (m->stop - m->start) - anchor) < 0.002);
    assert(st->previous_count == 1);
    sdr_view_back(st);
    assert(m->start == start && m->stop == stop && !st->previous_count);
    e.type = TIKU_EVENT_POINTER_DOWN; e.button = 1; e.modifiers = TIKU_MOD_SHIFT;
    assert(!tiku_sdr_app.event(st, &e) && st->nav_drag == 1);
    e.type = TIKU_EVENT_POINTER_MOVE; e.x = plot.x + plot.w * 3 / 4;
    assert(!tiku_sdr_app.event(st, &e));
    assert(m->start == start && m->stop == stop); /* no retune until release */
    e.type = TIKU_EVENT_POINTER_UP;
    assert(!tiku_sdr_app.event(st, &e) && !st->nav_drag);
    assert(fabs(m->stop - m->start - 12) < 0.05 && st->previous_count == 1);
    sdr_view_back(st);
    e.type = TIKU_EVENT_POINTER_DOWN; e.button = 2; e.modifiers = 0;
    e.x = plot.x + plot.w / 2;
    assert(!tiku_sdr_app.event(st, &e) && st->nav_drag == 2);
    e.type = TIKU_EVENT_POINTER_UP; e.x += 60;
    assert(!tiku_sdr_app.event(st, &e));
    assert(m->start < start && fabs(m->stop - m->start - 24) < 0.002);
    sdr_view_back(st);
    e.type = TIKU_EVENT_POINTER_DOWN;
    assert(!tiku_sdr_app.event(st, &e) && st->nav_drag);
    assert(!key_in(st, TIKU_KEY_ESCAPE, NULL) && !st->nav_drag);
    assert(m->start == start && m->stop == stop);
    for (int i = 0; i < 60; i++) sdr_zoom(st, 0.25, 0.5);
    assert(m->stop - m->start == SDR_SPAN_MIN && st->previous_count <= SDR_VIEWS);
    sdr_zoom(st, 0, 1e6);
    assert(m->start == SDR_TUNE_LO && m->stop == 2700.0);
    sdr_zoom(st, NAN, 0.5);
    assert(m->start == SDR_TUNE_LO);
    snprintf(st->shown, sizeof st->shown, "recording.sdrlog");
    assert(!sdr_enabled(st, CMD_ZOOM_IN) && !sdr_enabled(st, CMD_VIEW_BACK));
    sdr_zoom(st, 0.5, 0.5);
    assert(m->start == SDR_TUNE_LO && m->stop == 2700.0);
    st->shown[0] = '\0';
    sdr_model_range(m, start, stop);
    unsigned char values[256];
    memset(values, 100, sizeof values);
    m->clock = 10; frame_of(m, values);
    memset(values, 120, sizeof values);
    m->clock = 20; frame_of(m, values);
    memset(values, 180, sizeof values);
    m->clock = 30; frame_of(m, values);
    hover(st, plot.x + 200, fall.y + 2);
    assert(strstr(st->hover, "stored 50.0 dB") && strstr(st->hover, "20.000 s ago"));
    hover(st, plot.x + 200, fall.y + 3);
    assert(!st->hover[0]);                   /* blank area isn't a capture */
    e = (tiku_event_t){.type = TIKU_EVENT_POINTER_DOWN, .button = 1,
        .modifiers = TIKU_MOD_OPTION, .x = plot.x + 200, .y = fall.y + 2};
    assert(!tiku_sdr_app.event(st, &e) && m->wf_selected == 2);
    int row = sdr_history_row(m, m->wf_selected);
    assert(m->wf_at[row] == 10);
    sdr_history_scroll(m, 2);
    m->clock = 40; frame_of(m, values);
    assert(m->wf_selected == 3 && m->wf_offset == 3);
    assert(sdr_history_row(m, m->wf_selected) == row);
    sdr_paint(st);
    assert(!tiku_surface_png(st->surface, "build/tests/test_sdr_history.png"));
    for (int i = 0; i < SDR_ROWS; i++) {
        m->clock = 41 + i;
        frame_of(m, values);
    }
    assert(m->wf_selected == -1 && m->wf_count == SDR_ROWS);
    assert(sdr_history_row(m, -1) == -1 && sdr_history_row(m, SDR_ROWS) == -1);
    sdr_history_scroll(m, -10000);
    assert(m->wf_offset == 0);
    sdr_model_range(m, 2436, 2438);
    assert(!m->wf_count && m->wf_selected == -1 && !m->wf_offset);
    tiku_sdr_app.stop(st);
}

static void drawn(const tiku_app_services_t *services)
{
    sdr_t *st;
    sdr_model_t *m;
    tiku_rect_t plot, fall, was, r;
    unsigned char v[256];
    char line[1200];
    int mid;

    st = started(services);
    m = &st->model;
    assert(st->fall_on && !sdr_marks_out(m));
    assert(!sdr_enabled(st, CMD_NEXT_PEAK) &&
           !sdr_enabled(st, CMD_FIELD + SDR_F_MARK));
    assert(!sdr_enabled(st, CMD_PAUSE) && st->dialog.focus == CMD_CONNECT);
    memset(v, 100, sizeof v);
    v[m->k0 + 60] = 200;                    /* the view's bins 60 and 140 */
    v[m->k0 + 140] = 180;
    frame_of(m, v);
    sdr_layout(st, &plot, &fall);
    mid = plot.y + plot.h / 2;
    assert(fall.y < plot.y && fall.h > 0);      /* above the spectrum */

    /* Trace 2 a max hold from the lists, trace 3 the latest from the
     * menu; the average over eight; all three said under the pointer. */
    choose(st, SDR_C_TRACE, 1);
    assert(st->trace_sel == 1 && marked(CMD_TRACE_SEL + 1) == 1);
    choose(st, SDR_C_TYPE, 3);
    assert(m->type[1] == SDR_T_MAX && marked(CMD_TYPE + SDR_T_MAX) == 1);
    assert(tiku_sdr_app.pick(st, st->id, CMD_TRACE_SEL + 2) == 0);
    assert(tiku_sdr_app.pick(st, st->id, CMD_TYPE + SDR_T_WRITE) == 0);
    assert(m->type[2] == SDR_T_WRITE && st->trace_sel == 2);
    type_field(st, SDR_F_AVG, "8");
    assert(m->avg_count == 8);
    type_field(st, SDR_F_AVG, "0");
    assert(m->avg_count == 8 && strstr(st->note, "1 to 100"));
    assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0 && editing(st) < 0);
    pointer_at(st, TIKU_EVENT_POINTER_MOVE, column(st, 60), mid);
    assert(strstr(st->hover, "1: avg 100.0 dB · 2: max 100.0 dB · 3: 100.0"));

    /* Active puts the marker out on the highest peak; Next Peak moves it
     * down to the next. */
    click_control(st, CMD_SECTION + SDR_S_MARK);
    click_control(st, CMD_MARK_ACTIVE);
    assert(m->mark[0].on && sdr_mark_bin(m, 0) == 60);
    assert(marked(CMD_MARK_ACTIVE) == 1 && marked(CMD_TRACK) == 1);
    assert(offered(CMD_PEAK_SEARCH) == 1 &&
           sdr_enabled(st, CMD_FIELD + SDR_F_MARK));
    click_control(st, CMD_NEXT_PEAK);
    assert(sdr_mark_bin(m, 0) == 140);

    /* Pressed away from it, the selected marker comes to the pointer and
     * is dragged; let go, it climbs onto the peak there. */
    pointer_at(st, TIKU_EVENT_POINTER_DOWN, column(st, 100), mid);
    assert(m->mark_held == 0 && sdr_mark_bin(m, 0) == 100);
    pointer_at(st, TIKU_EVENT_POINTER_MOVE, column(st, 120), mid);
    assert(sdr_mark_bin(m, 0) == 120);
    pointer_at(st, TIKU_EVENT_POINTER_UP, column(st, 137), mid);
    assert(m->mark_held == -1 && sdr_mark_bin(m, 0) == 140);

    /* Marker 2 from the list, out by key on the free peak; a press beside
     * M1 takes M1 up; its frequency typed; Delete takes it in. */
    choose(st, SDR_C_MARKER, 1);
    assert(m->mark_sel == 1 && !sdr_enabled(st, CMD_NEXT_PEAK));
    assert(key_in(st, 'm', "m") == 0 && sdr_mark_bin(m, 1) == 60);
    pointer_at(st, TIKU_EVENT_POINTER_DOWN, column(st, 141), mid);
    pointer_at(st, TIKU_EVENT_POINTER_UP, column(st, 141), mid);
    assert(m->mark_sel == 0 && sdr_mark_bin(m, 0) == 140 &&
           sdr_mark_bin(m, 1) == 60);
    type_field(st, SDR_F_MARK, "2430");
    assert(sdr_mark_bin(m, 0) == 31);
    assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0);
    assert(key_in(st, TIKU_KEY_DELETE, NULL) == 0);
    assert(!m->mark[0].on && m->mark[1].on && sdr_marks_out(m));
    click_control(st, CMD_MARK_CLEAR);
    assert(!sdr_marks_out(m) && offered(CMD_MARK_CLEAR) == 0);

    /* The spectrogram off: the spectrum takes its room. */
    click_control(st, CMD_SECTION + SDR_S_DISPLAY);
    assert(sdr_control_rect(st, CMD_MARK_ACTIVE).w == 0);
    type_field(st, SDR_F_REF, "130");
    type_field(st, SDR_F_DIV, "5");
    assert(m->manual_scale && m->scale_hi == 130 && m->scale_lo == 80);
    type_field(st, SDR_F_DIV, "3");
    assert(m->div == 5 && strstr(st->note, "per division"));
    type_field(st, SDR_F_REF, "nan");
    assert(m->scale_hi == 130);
    type_field(st, SDR_F_CEILING, "120");
    type_field(st, SDR_F_FLOOR, "30");
    type_field(st, SDR_F_FLOOR, "121");
    assert(m->manual_color && m->floor_db == 30 && m->ceiling_db == 120);
    assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0);
    click_control(st, CMD_SCALE_AUTO);
    click_control(st, CMD_COLOR_AUTO);
    assert(!m->manual_scale && !m->manual_color);
    assert(tiku_surface_png(st->surface, "build/tests/test_sdr_scales.png") == 0);
    for (int i = 0; i < st->dialog.count; i++) {
        const tiku_dialog_control_t *c = &st->dialog.control[i];
        assert(c->rect.w > 0 && c->rect.h > 0 && c->rect.y >= 0);
    }
    sdr_layout(st, &was, &fall);
    click_control(st, CMD_WATERFALL);
    sdr_layout(st, &plot, &fall);
    assert(!st->fall_on && fall.h == 0 && plot.y < was.y &&
           plot.h > was.h * 3 / 2 && marked(CMD_WATERFALL) == 0);
    r = sdr_control_rect(st, CMD_WATERFALL);
    sdr_paint(st);
    assert(tiku_peek(st->surface, r.x + r.w - 34 + 8, r.y + 2 + 9) !=
           TIKU_C_SELECT);
    assert(key_in(st, 'w', "w") == 0 && st->fall_on && marked(CMD_WATERFALL));
    sdr_paint(st);
    assert(tiku_peek(st->surface, r.x + r.w - 34 + 8, r.y + 2 + 9) ==
           TIKU_C_SELECT);

    /* Marker to Center: the view moved under it, its span kept. */
    assert(key_in(st, '1', "1") == 0 && m->mark_sel == 0);
    assert(key_in(st, 'm', "m") == 0 && sdr_mark_bin(m, 0) == 60);
    assert(tiku_sdr_app.pick(st, st->id, CMD_MARK_CENTER) == 0);
    assert(m->start == 2422.5 && m->stop == 2446.5);

    /* In a sweep a press on the spectrum moves a marker, not the view;
     * one on the spectrogram still tunes Live there. */
    assert(tiku_sdr_app.pick(st, st->id, CMD_LIVE) == 0);
    for (int c = m->first; c <= m->last; c += SDR_SLICE_STEP) {
        spec_line(line, sizeof line, c, 128, 80, c == 2420 ? 83 : -1, 200);
        assert(sdr_model_line(m, line) == 0);
    }
    assert(sdr_model_line(m, "SWEEP 6") == 1 && sdr_marks_out(m));
    sdr_layout(st, &plot, &fall);
    mid = plot.y + plot.h / 2;
    pointer_at(st, TIKU_EVENT_POINTER_DOWN, column(st, 20), mid);
    pointer_at(st, TIKU_EVENT_POINTER_UP, column(st, 20), mid);
    assert(is_band(m) && sdr_mark_bin(m, 0) == 20);
    hover(st, column(st, 20), fall.y);
    assert(strstr(st->hover, "click to tune here"));
    hover(st, column(st, 20), mid);
    assert(!strstr(st->hover, "click to tune here"));
    pointer_at(st, TIKU_EVENT_POINTER_DOWN, column(st, 20), fall.y + 4);
    pointer_at(st, TIKU_EVENT_POINTER_UP, column(st, 20), fall.y + 4);
    assert(sdr_model_is_live(m));

    /* Acquisition mode names do not double as a connection indicator. */
    {
        double a = m->start, b = m->stop;
        if (st->collapsed & (1u << SDR_S_FREQ))
            click_control(st, CMD_SECTION + SDR_S_FREQ);
        sdr_paint(st);
        publish(st);                    /* as the tick does on a change */
        assert(!strcmp(sdr_label(st, CMD_LIVE), "Mode: Live") && marked(CMD_LIVE));
        click_control(st, CMD_LIVE);
        assert(is_band(m) && !sdr_model_is_live(m) && !marked(CMD_LIVE));
        sdr_paint(st);
        assert(!strcmp(sdr_label(st, CMD_LIVE), "Mode: Sweep"));
        type_field(st, SDR_F_STOP, "2500");       /* another wide view */
        assert(key_in(st, TIKU_KEY_ESCAPE, NULL) == 0 && m->stop == 2500);
        assert(key_in(st, 'l', "l") == 0 && m->start == a && m->stop == b);
        assert(key_in(st, 'l', "l") == 0 && m->start == SDR_BAND_START &&
               m->stop == 2500);
    }
    /* Divider drag changes the split, and large windows do not index past
     * the bounded waterfall history. */
    sdr_layout(st, &plot, &fall);
    int old_height = fall.h;
    pointer_at(st, TIKU_EVENT_POINTER_DOWN, fall.x + 50, fall.y + fall.h + 3);
    assert(st->divider_drag);
    pointer_at(st, TIKU_EVENT_POINTER_MOVE, fall.x + 50, 300);
    pointer_at(st, TIKU_EVENT_POINTER_UP, fall.x + 50, 300);
    sdr_layout(st, &plot, &fall);
    assert(!st->divider_drag && fall.h > old_height);
    tiku_event_t resize = {.type = TIKU_EVENT_RESIZE, .width = 1200, .height = 1800};
    assert(tiku_sdr_app.event(st, &resize) == 0);
    sdr_layout(st, &plot, &fall);
    assert(fall.h > SDR_ROWS);
    resize.width = 650; resize.height = 570;
    assert(tiku_sdr_app.event(st, &resize) == 0);
    for (int i = 0; i < st->dialog.count; i++) {
        const tiku_dialog_control_t *ctl = &st->dialog.control[i];
        assert(ctl->rect.y + ctl->rect.h <= st->h);
        assert(ctl->rect.x + ctl->rect.w <= st->w);
    }
    tiku_sdr_app.stop(st);
}

/** @brief Saved setups and references validate before changing the model. */
static void workspace_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    char path[600], line[1200];
    assert(st);
    sdr_model_init(&st->model); sdr_tools_init(st);
    st->fall_on = 1; st->fall_percent = 42;
    st->model.type[1] = SDR_T_MAX;
    st->occupancy.threshold = 71;
    st->trigger.pre_seconds = 7;
    snprintf(path, sizeof path, "%s/setup.sdrpreset", dir);
    assert(!sdr_setup_save(st, path));
    st->fall_percent = 20; st->model.type[1] = SDR_T_OFF;
    assert(!sdr_setup_load(st, path));
    assert(st->fall_percent == 42 && st->model.type[1] == SDR_T_MAX &&
           st->occupancy.threshold == 71 && st->trigger.pre_seconds == 7);
    FILE *f = fopen(path, "w"); assert(f);
    fputs("TikuSDR-setup 1\nnan 2449\n", f); fclose(f);
    assert(sdr_setup_load(st, path) == -1 && st->fall_percent == 42);
    unlink(path);
    snprintf(path, sizeof path, "%s/reference.sdrref", dir);
    spec_line(line, sizeof line, 2437, 256, 100, 140, 190);
    assert(sdr_model_line(&st->model, line) == 1);
    assert(!sdr_reference_save(st, path) && !sdr_reference_load(st, path));
    assert(sdr_reference_matches(st));
    assert(st->reference.db[140 - st->model.k0] == st->model.avg[140 - st->model.k0]);
    sdr_model_range(&st->model, 2400, 2424);
    assert(!sdr_reference_matches(st));
    f = fopen(path, "w"); assert(f);
    fputs("TikuSDR-reference 1\n513 2400 0.1 1 256 60 1\nc61\n", f); fclose(f);
    assert(sdr_reference_load(st, path) == -1 && st->reference.valid);
    unlink(path);
    assert(mkfifo(path, 0600) == 0);
    assert(sdr_reference_load(st, path) == -1); /* does not block on a pipe */
    unlink(path);
    assert(setenv("HOME", dir, 1) == 0);
    st->fall_percent = 51;
    sdr_preferences(st, 1);
    st->fall_percent = 20;
    sdr_preferences(st, 0);
    assert(st->fall_percent == 51);
    snprintf(path, sizeof path, "%s/.config/TikuDesktop/TikuSDR.prefs", dir); unlink(path);
    snprintf(path, sizeof path, "%s/.config/TikuDesktop", dir); assert(!rmdir(path));
    snprintf(path, sizeof path, "%s/.config", dir); assert(!rmdir(path));
    assert(setenv("HOME", "/dev/null", 1) == 0);
    free(st);
}

/** @brief Activity counts exclude uncovered channels and reset on grid changes. */
static void measurement_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    char path[600], line[1200], health[200], name[32];
    double center, width;
    assert(st);
    sdr_model_init(&st->model); sdr_tools_init(st);
    st->model.clock = 1;
    spec_line(line, sizeof line, 2437, 256, 100, 140, 190);
    assert(sdr_model_line(&st->model, line) == 1);
    sdr_observe(st);
    assert(st->occupancy.seen[5] == 1 && st->occupancy.busy[5] == 1);
    assert(st->occupancy.seen[0] == 0); /* Wi-Fi 1 outside the observed range */
    st->model.clock = 4;
    spec_line(line, sizeof line, 2437, 256, 80, -1, 80);
    assert(sdr_model_line(&st->model, line) == 1);
    sdr_observe(st);
    assert(st->occupancy.seen[5] == 2 && st->occupancy.busy[5] == 1 &&
           st->occupancy.last[5] - st->occupancy.first[5] == 3);
    sdr_channel(13 + 38, name, sizeof name, &center, &width);
    assert(center == 2426 && width == 2 && !strcmp(name, "BLE 38"));
    sdr_channel(68, name, sizeof name, &center, &width);
    assert(center == 2480 && !strcmp(name, "15.4 26"));
    snprintf(path, sizeof path, "%s/activity.csv", dir);
    assert(!sdr_occupancy_export(st, path));
    assert(file_has(path, "Wi-Fi 6,2437.000,20.000,60.000,2,1,50.000,3.000"));
    assert(file_has(path, ",0,0,NA,NA\n"));
    unlink(path);
    sdr_model_range(&st->model, 2396, 2492);
    assert(sdr_model_line(&st->model, "SWEEP 6") == 0 && st->model.incomplete == 1);
    assert(sdr_model_line(&st->model, "SPEC broken") == -1 && st->model.rejected == 1);
    st->state = SDR_RUNNING; st->last_frame = 1000000; st->now = 5000000;
    sdr_health_text(st, health, sizeof health);
    assert(strstr(health, "STALE") && strstr(health, "clipping: not reported"));
    st->paused = 1;
    sdr_health_text(st, health, sizeof health); assert(strstr(health, "Paused"));
    free(st);
}

/** @brief Capabilities gate acquisition; recordings preserve explicit settings. */
static void acquisition_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    char path[600], line[1200];
    assert(st);
    sdr_model_init(&st->model); sdr_tools_init(st); st->state = SDR_RUNNING;
    assert(!sdr_caps_parse(st, "SDR bank 1 rates 40 nfft 256 tune 2700 2200"));
    assert(!sdr_caps_parse(st, "SDR bank 1 rates 40 nfft 256 tune 2200"));
    assert(sdr_caps_parse(st, "SDR bank 1 rates 40 20 4 nfft 64 256 tune 2200 2700"));
    assert(st->caps_rates == 38 && st->caps_ffts == 5);
    assert(sdr_acquisition_valid(st));
    sdr_acquisition_cycle(st, 1); assert(st->model.nfft == 64);
    sdr_acquisition_cycle(st, 1); assert(st->model.nfft == 256);
    sdr_acquisition_cycle(st, 0); assert(st->model.rate == 1);
    sdr_model_range(&st->model, 2436, 2438);
    sdr_acquisition_cycle(st, 0); assert(st->model.rate == 2);
    assert(sdr_acquisition_valid(st));
    snprintf(path, sizeof path, "%s/explicit.sdrlog", dir);
    assert(!sdr_rec_start(st, path));
    spec_at(line, sizeof line, 2437, 20000000, 256, 90, 130, 150);
    st->now += 1000000;
    assert(sdr_model_line(&st->model, line) == 1);
    sdr_rec_line(st, line, 1); sdr_rec_stop(st);
    st->state = SDR_IDLE;
    assert(!sdr_play_start(st, path));
    sdr_play_seek(st, 1); sdr_play_tick(st);
    assert(st->model.rate == 2 && st->model.nfft == 256 && st->model.spectra == 1);
    sdr_play_stop(st); unlink(path);
    /* Every implemented FFT size also stitches the complete wide-band sweep. */
    st->model.rate_override = 0;
    for (int fft = 64; fft <= 256; fft *= 2) {
        st->model.fft_override = fft;
        sdr_model_range(&st->model, 2396, 2492);
        for (int c = st->model.first; c <= st->model.last; c += SDR_SLICE_STEP) {
            held_line(line, sizeof line, c, fft, 100, 60);
            assert(sdr_model_line(&st->model, line) == 0);
        }
        assert(sdr_model_line(&st->model, "SWEEP 6") == 1);
        assert(st->model.n > 0 && st->model.n <= SDR_BINS && st->model.db[20] == 50);
    }
    free(st);
}

/** @brief RBW: the resolutions a view offers, coarsest first, and the
 *         acquisition each picks -- one capture where one holds the view,
 *         else narrower slices; kept across a view it can follow, dropped
 *         from one it cannot; chosen and cycled once the board's caps are
 *         known, and the FFT cycle taking over from it. */
static void rbw_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    sdr_model_t *m;
    double k[SDR_RBW_MAX];
    char cmd[64], line[1200], path[600];
    int n, rate, nfft;

    assert(st);
    sdr_model_init(&st->model);
    sdr_tools_init(st);
    m = &st->model;
    /* Live, 24 MHz about 2437: every bin spacing the board can give it. */
    assert(m->start == 2425 && !m->sweep);
    assert(fabs(sdr_model_auto_bin_khz(m) - 156.25) < 1e-9);
    n = sdr_model_rbw_options(m, k, SDR_RBW_MAX);
    assert(n == 10 && k[0] == 1250 && k[n - 1] == 15.625);
    for (int i = 1; i < n; i++) assert(k[i] < k[i - 1]);
    assert(!sdr_model_rbw_plan(m, 156.25, &rate, &nfft) && rate == 1 &&
           nfft == 256);                        /* one capture at 40 MS/s */
    assert(!sdr_model_rbw_plan(m, 78.125, &rate, &nfft) && rate == 3 &&
           nfft == 128);                        /* fewest bins: 3 x 128 */
    assert(!sdr_model_rbw_plan(m, 15.625, &rate, &nfft) && rate == 5 &&
           nfft == 256);
    /* 15.625 kHz bins: 4 MS/s slices 3 MHz apart, stitched into a frame. */
    m->rbw_bin_khz = 15.625;
    sdr_model_range(m, 2425, 2449);
    assert(m->sweep && m->rate == 5 && m->nfft == 256 && m->slice_step == 3);
    assert(sdr_model_slices(m) == 9 && m->first == 2426 && m->last == 2450);
    assert(!strcmp(sdr_command(m, cmd, sizeof cmd),
                   "sdr sweep 2426 2450 3 5 256"));
    assert(fabs(sdr_model_bin_khz(m) - 15.625) < 1e-9 && m->n == SDR_BINS);
    for (int c = m->first; c <= m->last; c += m->slice_step) {
        int at = snprintf(line, sizeof line, "SPEC %d 4000000 60 256 ", c);
        for (int j = 0; j < 256; j++)
            at += snprintf(line + at, sizeof line - (size_t)at, "%02x", 100);
        snprintf(line + at, sizeof line - (size_t)at, " held");
        assert(sdr_model_line(m, line) == 0);
    }
    assert(sdr_model_line(m, "SWEEP 9") == 1 && m->db[0] == 50.0f);
    /* Kept across the band, 33 slices; dropped from all of 2200-2700,
     * which would take 167, leaving 39.0625 kHz the finest there. */
    sdr_model_range(m, SDR_BAND_START, SDR_BAND_STOP);
    assert(m->rbw_bin_khz == 15.625 && sdr_model_slices(m) == 33);
    sdr_model_range(m, 2200, 2700);
    assert(m->rbw_bin_khz == 0 && m->acq_dropped && m->rate == 1 &&
           m->nfft == 128 && sdr_model_slices(m) == 32);
    m->acq_dropped = 0;
    n = sdr_model_rbw_options(m, k, SDR_RBW_MAX);
    assert(n > 0 && k[n - 1] == 39.0625);
    /* Chosen only with the board running and its caps known. */
    sdr_model_range(m, 2425, 2449);
    st->state = SDR_RUNNING;
    sdr_rbw_choose(st, 15.625);
    assert(m->rbw_bin_khz == 0 && !m->sweep);
    assert(sdr_caps_parse(st, "SDR bank 1 rates 80 40 20 10 8 4 nfft 64 128 "
                              "256 tune 2200 2700"));
    sdr_rbw_choose(st, 15.625);
    assert(m->rbw_bin_khz == 15.625 && m->sweep && sdr_acquisition_valid(st));
    assert(strstr(st->note,
                  "RBW 22.5 kHz: 256-point FFTs at 4 MS/s, 9 slices"));
    /* Recorded, it plays back as the same 4 MS/s sweep. */
    snprintf(path, sizeof path, "%s/rbw.sdrlog", dir);
    assert(!sdr_rec_start(st, path));
    for (int c = m->first; c <= m->last; c += m->slice_step) {
        int at = snprintf(line, sizeof line, "SPEC %d 4000000 60 256 ", c);
        for (int j = 0; j < 256; j++)
            at += snprintf(line + at, sizeof line - (size_t)at, "%02x", 100);
        snprintf(line + at, sizeof line - (size_t)at, " held");
        assert(sdr_model_line(m, line) == 0);
        sdr_rec_line(st, line, 0);
    }
    st->now += 1000000;
    assert(sdr_model_line(m, "SWEEP 9") == 1);
    sdr_rec_line(st, "SWEEP 9", 1);
    sdr_rec_stop(st);
    st->state = SDR_IDLE;
    assert(!sdr_play_start(st, path));
    assert(m->rbw_bin_khz == 0);                /* the recording's own */
    sdr_play_seek(st, 2);
    for (int i = 0; i < 4; i++) sdr_play_tick(st);
    assert(m->sweep && m->rate == 5 && m->nfft == 256 &&
           m->slice_step == 3 && m->spectra == 1);
    sdr_play_stop(st);
    unlink(path);
    st->state = SDR_RUNNING;
    sdr_rbw_choose(st, 15.625);
    sdr_rbw_cycle(st);                          /* the finest: back to Auto */
    assert(m->rbw_bin_khz == 0 && !m->sweep && m->rate == 1 && m->nfft == 256);
    sdr_rbw_cycle(st);                          /* Auto: the coarsest */
    assert(m->rbw_bin_khz == 1250 && m->rate == 0 && m->nfft == 64);
    sdr_acquisition_cycle(st, 1);               /* the FFT cycle takes over */
    assert(m->rbw_bin_khz == 0 && m->fft_override == 128);
    /* A board that takes 40 MS/s and 256 points alone: one choice. */
    assert(sdr_caps_parse(st, "SDR bank 1 rates 40 nfft 256 tune 2200 2700"));
    n = sdr_model_rbw_options(m, k, SDR_RBW_MAX);
    assert(n == 1 && k[0] == 156.25);
    free(st);
}

/** @brief Trigger history survives capture, replays, and stops on its deadline. */
static void trigger_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    char path[600], line[1200];
    assert(st);
    sdr_model_init(&st->model); sdr_tools_init(st);
    st->state = SDR_RUNNING; st->trigger.pre_seconds = 2; st->trigger.post_seconds = 1;
    if (access("/dev/full", W_OK) == 0) {
        assert(sdr_trigger_arm(st, "/dev/full") == -1);
        assert(!st->trigger.armed && !st->rec.file);
    }
    snprintf(path, sizeof path, "%s/trigger.sdrlog", dir);
    assert(!sdr_trigger_arm(st, path));
    for (int i = 0; i < 5; i++) {
        st->now = (int64_t)i * 1000000;
        spec_line(line, sizeof line, 2437, 256, 80, 140, i == 4 ? 180 : 80);
        assert(sdr_model_line(&st->model, line) == 1);
        sdr_trigger_line(st, line, 1);
    }
    assert(!st->trigger.armed && st->trigger.fired && st->rec.frames == 3);
    assert(st->rec.began == 2000000 && file_has(path, "2.000 TRIGGER threshold"));
    st->now = 4999999; sdr_trigger_tick(st); assert(st->rec.file);
    st->now++; sdr_trigger_tick(st); assert(!st->rec.file && !st->trigger.fired);
    st->state = SDR_IDLE;
    assert(!sdr_play_start(st, path));
    sdr_play_seek(st, st->play.total); sdr_play_tick(st);
    assert(st->model.spectra == 3 && st->play.total == 2);
    sdr_play_stop(st); st->shown[0] = 0; st->state = SDR_RUNNING; st->paused = 0;
    assert(!sdr_trigger_arm(st, path));
    for (int i = 0; i < SDR_PRE_LINES + 20; i++) {
        st->now += 1000;
        spec_line(line, sizeof line, 2437, 256, 80, -1, 80);
        assert(sdr_model_line(&st->model, line) == 1);
        sdr_trigger_line(st, line, 1);
    }
    assert(st->trigger.count == SDR_PRE_LINES && st->trigger.armed);
    spec_line(line, sizeof line, 2437, 256, 80, 140, 180);
    assert(sdr_model_line(&st->model, line) == 1);
    sdr_trigger_line(st, line, 1);
    assert(st->trigger.fired && st->rec.frames <= SDR_PRE_LINES);
    sdr_navigate(st, 2436, 2438, 0);
    assert(!st->trigger.armed && !st->rec.file);
    unlink(path); free(st);
}

/** @brief Bookmarks persist beside a recording; looping uses bounded seeking. */
static void bookmark_tests(const tiku_app_services_t *services, const char *dir)
{
    char path[600], sidecar[620], line[1200];
    snprintf(path, sizeof path, "%s/bookmarks.sdrlog", dir);
    FILE *f = fopen(path, "w"); assert(f);
    fputs("# TikuSDR recording 3\n0 VIEW range 2425 2449\n", f);
    spec_line(line, sizeof line, 2437, 256, 90, 140, 180);
    for (int i = 0; i < 10; i++) fprintf(f, "%d %s\n", i, line);
    fclose(f);
    sdr_t *st = started(services); st->looking = 0;
    assert(!sdr_play_start(st, path));
    sdr_play_seek(st, 2); sdr_play_tick(st);
    snprintf(st->book_label, sizeof st->book_label, "Interference peak");
    sdr_book_add(st); assert(st->book_count == 1 && st->books[0].at == 2);
    sdr_pick(st, st->id, CMD_LOOP_A);
    sdr_play_seek(st, 4); sdr_play_tick(st);
    sdr_pick(st, st->id, CMD_LOOP_B);
    sdr_book_add(st);
    assert(st->play.loop_a == 2 && st->play.loop_b == 4);
    assert(!sdr_play_start(st, path));
    assert(st->book_count == 2 && !strcmp(st->books[0].label, "Interference peak"));
    sdr_book_next(st); sdr_play_tick(st);
    assert(st->play.clock == 2000000 && st->paused);
    assert(strstr(st->note, "Interference peak"));
    sdr_pick(st, st->id, CMD_LOOP); sdr_play_tick(st);
    assert(st->play.loop && !st->paused);
    st->now += 3000000; sdr_play_tick(st);
    assert(st->play.seeking && st->play.resume_seek);
    sdr_play_tick(st);
    assert(st->play.clock == 2000000 && !st->paused);
    /* The same command also loops a recording that already reached EOF. */
    st->play.loop = 0;
    sdr_play_seek(st, 9); sdr_play_tick(st); st->paused = 0;
    sdr_play_tick(st); assert(!st->play.file);
    sdr_pick(st, st->id, CMD_LOOP); sdr_play_tick(st);
    assert(st->play.loop && st->play.file && !st->paused);
    sdr_pick(st, st->id, CMD_SECTION + SDR_S_MEASURE);
    type_field(st, SDR_F_BOOK, "A new event");
    assert(!strcmp(st->book_label, "A new event"));
    sdr_pick(st, st->id, CMD_OCCUPANCY);
    assert(st->occupancy.visible);
    for (int i = 0; i < 3; i++) { sdr_pick(st, st->id, CMD_OCC_PLAN); sdr_paint(st); }
    tiku_event_t resize = {.type = TIKU_EVENT_RESIZE, .width = 610, .height = 570};
    sdr_event(st, &resize);
    st->occupancy.plan = 1;
    sdr_paint(st);
    sdr_pick(st, st->id, CMD_OCC_PAGE);
    assert(st->occupancy.page == 1); /* BLE remains readable at minimum width */
    snprintf(sidecar, sizeof sidecar, "%s/restore.sdrpreset", dir);
    assert(!sdr_setup_save(st, sidecar));
    assert(!sdr_setup_load(st, sidecar) && !st->play.file && !st->shown[0]);
    assert(!sdr_play_start(st, path));
    unlink(sidecar);
    sdr_pick(st, st->id, CMD_BOOK_CLEAR); assert(!st->book_count);
    tiku_sdr_app.stop(st);
    snprintf(sidecar, sizeof sidecar, "%s.sdrmarks", path); unlink(sidecar);
    unlink(path);
}

/** @brief C5 bands constrain tuning, expose 5 GHz channels and survive recording playback. */
static void dual_band_tests(const char *dir)
{
    sdr_t *st = calloc(1, sizeof *st);
    tiku_menu_list_t menu = {0};
    char line[1200], path[600];
    assert(st);
    st->fd = -1;
    st->state = SDR_RUNNING;
    sdr_model_init(&st->model);
    sdr_tools_init(st);
    snprintf(st->mcu, sizeof st->mcu, "ESP32-C5");
    st->caps_inflight = 1;
    take_line(st, "SDR bank yes rates 80 40 20 10 8 4 nfft 64 128 256 tune 2400 2500");
    assert(st->caps_known == 1 && st->caps_band_count == 1);
    take_prompt(st);
    assert(st->caps_inflight == 2 && st->pending);
    take_line(st, "SDR bands 2400 2500 4900 5900 bank_bytes 131072");
    take_prompt(st);
    assert(st->caps_band_count == 2 && !st->caps_inflight && !st->pending);
    assert(sdr_tuning_valid(st, 4900, 5900));
    assert(!sdr_tuning_valid(st, 2490, 4910) && !sdr_tuning_valid(st, 3000, 3000));
    const char *bad[] = {
        "SDR bands 2400 2500 4900 bank_bytes 131072",
        "SDR bands 2400 2500 2490 5900 bank_bytes 131072",
        "SDR bands 2400 2500 4900 999999999999999999999999 bank_bytes 131072",
        "SDR bands 2400 2500 bank_bytes 131072 junk",
        "SDR bands 2400 2500 bank_bytes 0",
        "SDR bands 2500 2400 bank_bytes 131072"
    };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        assert(!sdr_bands_parse(st, bad[i]) && st->caps_band_count == 2);
        assert(st->caps_band_hi[1] == 5900);
    }
    int rows = tune_rows(st, &menu);
    assert(rows == 27 && menu.item[18].command == CMD_TUNE5 + 180 && menu.item[18].enabled);
    sdr_model_range(&st->model, 5168, 5192);
    sdr_zoom(st, 1, 10000);
    assert(st->model.start == 4900 && st->model.stop == 5900);
    sdr_model_range(&st->model, 5168, 5192);
    assert(st->model.tune == 5180 && sdr_acquisition_valid(st));
    snprintf(path, sizeof path, "%s/c5-5ghz.sdrlog", dir);
    assert(!sdr_rec_start(st, path));
    held_line(line, sizeof line, 5180, 256, 100, 60);
    assert(sdr_model_line(&st->model, line) == 1);
    sdr_rec_line(st, line, 1);
    sdr_rec_stop(st);
    st->state = SDR_IDLE;
    assert(!sdr_play_start(st, path));
    sdr_play_seek(st, 1); sdr_play_tick(st);
    assert(st->model.tune == 5180 && st->model.spectra == 1);
    sdr_play_stop(st);
    unlink(path);
    assert(sdr_caps_parse(st, "SDR bank yes rates 40 nfft 256 tune 2200 2700"));
    assert(st->caps_band_count == 1 && !sdr_acquisition_valid(st));
    assert(tune_rows(st, &menu) == 17);
    free(st);
}

/** @brief Check binary P4 spectra against corruption, stale claims and sequence replay. */
static void p4_tests(void)
{
    assert(sdr_is_p4("ESP32-P4") && sdr_is_p4("esp32p4") && !sdr_is_p4("esp32c5"));
    sdr_t *st=calloc(1,sizeof *st);assert(st);int pipes[2];assert(pipe(pipes)==0);
    st->fd=pipes[1];st->state=SDR_RUNNING;st->p4.enabled=1;st->p4.phase=2;
    st->p4.continuous=1;st->p4.session=5;st->p4.claim=7;st->p4.tune=2437;st->p4.nfft=256;
    sdr_model_init(&st->model);st->model.rate_override=1;st->model.fft_override=256;sdr_model_range(&st->model,2425,2449);
    uint8_t packet[340]={0};memcpy(packet,"SDRB",4);
    uint32_t values[]={1,340,7,5,7,9,2437,80000000,128,256,4,0,0x12345678,123,4,1,4,0,2};
    for(unsigned i=0;i<19;i++)p4_put(packet+4+4*i,values[i]);
    for(unsigned i=0;i<256;i++)packet[80+i]=(uint8_t)(i%128);
    p4_put(packet+336,p4_hash(packet,336));
    for(unsigned i=0;i<sizeof packet;i++){
        packet[i]^=1;st->p4.failed=0;p4_packet(st,packet,sizeof packet);assert(st->p4.failed && !st->p4.shot);packet[i]^=1;
        uint8_t ack[44];assert(read(pipes[0],ack,sizeof ack)>0);
    }
    st->p4.failed=0;p4_packet(st,packet,sizeof packet);
    assert(!st->p4.failed && st->p4.shot==9 && st->p4.dropped==4 && st->model.spectra==1);
    uint8_t ack[44];assert(read(pipes[0],ack,sizeof ack)>0);
    p4_packet(st,packet,sizeof packet);assert(st->p4.failed);assert(read(pipes[0],ack,sizeof ack)>0);
    for(unsigned offset=16;offset<=20;offset+=4){
        st->p4.failed=0;st->p4.shot=0;p4_put(packet+offset,p4_get(packet+offset)+1);p4_put(packet+336,p4_hash(packet,336));
        p4_packet(st,packet,sizeof packet);assert(st->p4.failed);assert(read(pipes[0],ack,sizeof ack)>0);
        p4_put(packet+offset,p4_get(packet+offset)-1);
    }
    st->p4.failed=0;st->p4.shot=0;p4_put(packet+336,p4_hash(packet,336));
    assert(sdr_p4_byte(st,0xc0) && sdr_p4_byte(st,0xf8));
    for(unsigned i=0;i<sizeof packet;i++){
        unsigned b=packet[i];
        if(b==0xc0 || b==0xdb || !b){assert(sdr_p4_byte(st,0xdb));b=b==0xc0?0xdc:b==0xdb?0xdd:0xde;}
        assert(sdr_p4_byte(st,(unsigned char)b));
    }
    assert(sdr_p4_byte(st,0xc0));assert(!st->p4.failed && st->p4.shot==9);assert(read(pipes[0],ack,sizeof ack)>0);
    assert(!sdr_p4_byte(st,'t'));
    memset(&st->p4,0,sizeof st->p4);st->p4.enabled=1;st->now=1000000;
    sdr_p4_open(st);assert(st->p4.phase==5 && st->state==SDR_STARTING);
    assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_prompt(st);assert(st->p4.failed);
    st->p4.failed=0;
    sdr_p4_line(st,"SDR caps flags=63 MHz=2412:2462 rate=80000000 words=1024 block=256 lease=30s");
    sdr_p4_prompt(st);assert(st->state==SDR_RUNNING && st->p4.phase==4);
    sdr_p4_tick(st);assert(st->p4.phase==1 && st->p4.tune==2437);
    assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_line(st,"SDRSTREAM start 1 2437 13 128 5 7");
    sdr_p4_prompt(st);assert(st->p4.phase==2 && st->p4.claim==7);
    assert(read(pipes[0],ack,sizeof ack)>0);
    st->paused=1;sdr_p4_tick(st);assert(st->p4.phase==3);
    assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_line(st,"SDRSTREAM stop 0 broken");assert(!st->stopped);
    sdr_p4_line(st,"SDRSTREAM stop 0 9 9 9 0 0 0 0");assert(st->stopped);
    sdr_p4_prompt(st);assert(st->p4.phase==4 && !st->p4.claim);
    sdr_p4_tick(st);assert(st->p4.phase==4);
    st->paused=0;sdr_model_range(&st->model,2430,2454);sdr_p4_tick(st);
    assert(st->p4.phase==1 && st->p4.tune==2442);assert(read(pipes[0],ack,sizeof ack)>0);
    st->now+=5000001;sdr_p4_tick(st);assert(st->p4.failed);
    close(pipes[0]);close(pipes[1]);free(st);
}

/** @brief Check contiguous I/Q geometry, signed tones, framing, loss and restart. */
static void p4_iq_tests(void)
{
    sdr_t *st=calloc(1,sizeof *st);assert(st);int pipes[2];assert(!pipe(pipes));uint8_t ack[128];
    st->fd=pipes[1];st->p4.enabled=1;st->now=1000000;sdr_model_init(&st->model);
    sdr_p4_open(st);assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_line(st,"SDR caps flags=1572927 MHz=2412:2462 rate=80000000 words=1024 block=256 lease=30s");
    sdr_p4_prompt(st);assert(st->p4.iq_rate==15625 && st->model.rate==6 && sdr_acquisition_valid(st));
    sdr_p4_tick(st);assert(st->p4.phase==2);int n=(int)read(pipes[0],ack,sizeof ack-1);assert(n>0);ack[n]=0;
    assert(strstr((char *)ack,"echo sdr iqexport 2437 10000 15625"));
    sdr_p4_line(st,"SDRIQSTART mhz=2437 rate=15625 hz=128 session=5 claim=7 frames=10000");assert(st->p4.ready);
    uint8_t packet[4180]={0};memcpy(packet,"SDRI",4);
    uint32_t values[]={1,4180,1,5,7,41,2437,15625,128,1024,0,0,123,0,0,5120,4991,0,0};
    for(unsigned i=0;i<19;i++)p4_put(packet+4+4*i,values[i]);
    for(int sign=-1;sign<=1;sign+=2){
        uint32_t hash=2166136261u;
        for(unsigned i=0;i<1024;i++){
            double a=sign*2*3.14159265358979323846*8*i/256;
            uint32_t word=(uint16_t)(int16_t)lround(10000*cos(a))|((uint32_t)(uint16_t)(int16_t)lround(10000*sin(a))<<16);
            p4_put(packet+80+4*i,word);hash=(hash^word)*16777619u;
        }
        p4_put(packet+72,hash);uint8_t bins[256];p4_iq_spectrum(packet+80,256,bins);
        unsigned peak=0;for(unsigned i=1;i<256;i++)if(bins[i]>bins[peak])peak=i;
        assert(peak==(unsigned)(128+sign*8) && bins[peak]>=159 && bins[peak]<=160);
    }
    p4_put(packet+4176,p4_hash(packet,4176));
    for(unsigned i=0;i<sizeof packet;i++){
        packet[i]^=1;st->p4.failed=0;p4_packet(st,packet,sizeof packet);assert(st->p4.failed && !st->p4.shot);
        packet[i]^=1;assert(read(pipes[0],ack,sizeof ack)>0);
    }
    for(unsigned off=16;off<80;off+=4){
        if(off==24 || off==52)continue;
        uint32_t old=p4_get(packet+off);p4_put(packet+off,old+1);p4_put(packet+4176,p4_hash(packet,4176));
        st->p4.failed=0;p4_packet(st,packet,sizeof packet);assert(st->p4.failed && !st->p4.shot);
        assert(read(pipes[0],ack,sizeof ack)>0);p4_put(packet+off,old);
    }
    p4_put(packet+4176,p4_hash(packet,4176));st->p4.failed=0;
    assert(sdr_p4_byte(st,0xc0) && sdr_p4_byte(st,0xf8));
    for(unsigned i=0;i<sizeof packet;i++){
        unsigned b=packet[i];if(!b || b==0xc0 || b==0xdb){assert(sdr_p4_byte(st,0xdb));b=b==0xc0?0xdc:b==0xdb?0xdd:0xde;}
        assert(sdr_p4_byte(st,(unsigned char)b));
    }
    assert(sdr_p4_byte(st,0xc0));assert(!st->p4.failed && st->p4.shot==41 && st->p4.sample_offset==1024 && st->model.spectra==1);
    assert(read(pipes[0],ack,sizeof ack)>0);
    p4_packet(st,packet,sizeof packet);assert(st->p4.failed);assert(read(pipes[0],ack,sizeof ack)>0);
    st->p4.failed=0;p4_put(packet+24,42);p4_put(packet+44,1024);p4_put(packet+52,132);p4_put(packet+4176,p4_hash(packet,4176));
    p4_packet(st,packet,sizeof packet);assert(!st->p4.failed && st->model.spectra==2);assert(read(pipes[0],ack,sizeof ack)>0);
    st->paused=1;sdr_p4_tick(st);assert(st->p4.phase==3);assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_stop(st);
    p4_put(packet+24,43);p4_put(packet+44,2048);p4_put(packet+4176,p4_hash(packet,4176));
    p4_packet(st,packet,sizeof packet);assert(!st->p4.failed && st->model.spectra==2);
    struct pollfd empty={pipes[0],POLLIN,0};assert(poll(&empty,1,0)==0);
    sdr_p4_line(st,"SDRIQEXPORT rc=-6 frames=2 samples=2048 rate=15625 dropped=0 missed=0 errors=0 stop=0");
    assert(st->stopped && !st->p4.failed);sdr_p4_prompt(st);assert(st->p4.phase==4 && !st->p4.claim);
    st->paused=0;sdr_p4_tick(st);assert(st->p4.phase==2);assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_p4_stop(st);assert(st->p4.phase==3);
    sdr_p4_line(st,"SDRIQSTART mhz=2437 rate=15625 hz=128 session=6 claim=8 frames=10000");assert(read(pipes[0],ack,sizeof ack)>0);
    sdr_model_t model;sdr_model_init(&model);tape_apply(&model,"VIEW range 2436.998 2437.002 256 7");
    assert(model.rate==6 && !model.sweep && fabs(model.bin_mhz-15625.0/256/1e6)<1e-12);
    tape_apply(&model,"VIEW range 2436.9995 2437.0005 128 8");assert(model.rate==7 && model.nfft==128);
    close(pipes[0]);close(pipes[1]);free(st);
}

int main(void)
{
    tiku_app_services_t services = {.open = opened, .frame = frame,
        .close = close_window, .place = place, .raise_window = raise_window,
        .menus = menus, .board_names = names, .board_port = port,
        .board_mcu = mcu, .board_release = release,
        .board_reclaim = reclaim_board, .pick = panel};
    sdr_t *st;
    char got[256], line[1200], dir[] = "/tmp/test_sdr_XXXXXX", rec[600];
    char rec2[600];
    int master;
    int64_t now = 0;

    /* Unit tests must never read or replace the user's saved workspace. */
    assert(setenv("HOME", "/dev/null", 1) == 0);
    p4_tests();
    p4_iq_tests();
    model_tests();
    held_tests();
    range_tests();
    marker_tests();
    scale_tests();
    assert(mkdtemp(dir));
    workspace_tests(dir);
    measurement_tests(dir);
    acquisition_tests(dir);
    dual_band_tests(dir);
    rbw_tests(dir);
    trigger_tests(dir);
    bookmark_tests(&services, dir);
    snprintf(rec, sizeof rec, "%s/rec.sdrlog", dir);
    snprintf(rec2, sizeof rec2, "%s/rec2.sdrlog", dir);
    master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    assert(master >= 0 && !grantpt(master) && !unlockpt(master));
    assert(!ptsname_r(master, slave_path, sizeof slave_path));

    splash_tests(&services);
    no_esp32(&services);
    board_read(master, got, sizeof got);
    drawn(&services);
    plot_navigation_tests(&services);
    navigation_tests(&services, dir);
    released = reclaimed = 0;
    st = started(&services);
    assert(frames >= 1 && menus_seen >= 1 && !strcmp(st->board, "c61"));
    assert(st->state == SDR_IDLE && st->note[0] == '\0');    /* nothing said */
    assert(st->looking && !st->alert.open && !released);  /* nothing touched */
    assert(!sdr_enabled(st, CMD_EXPORT) && !sdr_enabled(st, CMD_PICTURE));
    assert(offered(CMD_RECORD) == 0 && offered(CMD_EXPORT) == 0);
    assert(!strcmp(last_menus.menu[1].title, "File"));

    ticks(st, &now, 1);             /* an ESP32-C61 there: borrowed */
    assert(!st->looking && !st->alert.open);
    assert(st->state == SDR_RELEASING && released == 1 && !strcmp(lent, "c61"));
    sdr_board_said(st, TIKU_APP_BOARD_RELEASED, "another");
    assert(st->state == SDR_RELEASING);
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_RELEASED, "c61");
    assert(st->state == SDR_OPENING && st->fd >= 0);

    board_read(master, got, sizeof got);                    /* a bare return */
    assert(!strcmp(got, "\r"));
    say(master, "\r\ntikuOS:/> ");
    ticks(st, &now, 3);
    assert(st->state == SDR_STARTING);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr start\r"));
    say(master, "sdr start\r\nSDR ready\r\ntikuOS:/> ");
    ticks(st, &now, 3);
    assert(st->state == SDR_RUNNING);
    /* The menus follow the board between commands, with nothing picked. */
    assert(offered(CMD_RECORD) == 1 && offered(CMD_EXPORT) == 0);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr info\r"));
    assert(!sdr_enabled(st, CMD_FFT));
    say(master, "SDR bank 1 rates 80 40 20 10 8 4 nfft 64 128 256 tune 2200 2700" PROMPT);
    ticks(st, &now, 2);
    assert(st->caps_known == 1 && sdr_enabled(st, CMD_FFT));
    /* The RBW list shares Mode's row, at its right: Auto, then ten. */
    sdr_controls(st);
    assert(sdr_enabled(st, CMD_CHOICE + SDR_C_RBW) &&
           st->choice[SDR_C_RBW].count == 11 &&
           st->choice[SDR_C_RBW].selected == 0 &&
           !strcmp(st->choice[SDR_C_RBW].item[0].label, "Auto 225 kHz") &&
           !strcmp(st->choice[SDR_C_RBW].item[10].label, "22.5 kHz"));
    assert(sdr_control_rect(st, CMD_CHOICE + SDR_C_RBW).y ==
           sdr_control_rect(st, CMD_LIVE).y &&
           sdr_control_rect(st, CMD_CHOICE + SDR_C_RBW).x >
           sdr_control_rect(st, CMD_LIVE).x +
           sdr_control_rect(st, CMD_LIVE).w);
    board_read(master, got, sizeof got);
    assert(!strcmp(got, "sdr spec 2437 1 256\r"));
    spec_line(line, sizeof line, 2437, 256, 110, 140, 190);
    strcat(line, "\r\ntikuOS:/> ");
    say(master, line);
    ticks(st, &now, 4);
    assert(st->model.spectra == 1 && st->model.wf_count == 1);
    assert(st->model.db[140 - st->model.k0] == 95.0f &&
           st->model.gain == 76);
    assert(offered(CMD_EXPORT) == 1 && offered(CMD_PICTURE) == 1);
    board_read(master, got, sizeof got);                    /* the next ask */
    assert(!strcmp(got, "sdr spec 2437 1 256\r"));

    /* A hover over the peak names its frequency and channels. */
    {
        tiku_rect_t plot, fall;
        sdr_layout(st, &plot, &fall);
        hover(st, plot.x + (140 - st->model.k0) * plot.w / st->model.n + 1,
              plot.y + 4);
        assert(strstr(st->hover, "MHz") && strstr(st->hover, "Wi-Fi"));
        st->hover[0] = '\0';
    }
    sdr_paint(st);
    assert(last_px != NULL);
    assert(tiku_surface_png(st->surface, "build/tests/test_sdr.png") == 0 ||
           tiku_surface_png(st->surface, "test_sdr.png") == 0);
    record(st, master, &now, dir);
    exports(st, dir);
    fields(st, master, &now);
    /* Return to a live view for the receiver-control protocol test. */
    assert(tiku_sdr_app.pick(st, st->id, CMD_LIVE) == 0);
    gain_tests(st, master, &now);
    transmit_tests(st, master, &now, dir);
    snprintf(st->mcu, sizeof st->mcu, "ESP32-C61");
    sdr_tx_init(st);
    transmit_tests(st, master, &now, dir);
    assert(tiku_sdr_app.pick(st, st->id, CMD_LIVE) == 0);
    /* A second recording, still going when the board is given back. */
    assert(tiku_sdr_app.pick(st, st->id, CMD_RECORD) == 0);
    tiku_sdr_app.picked(st, st->id, rec2);
    assert(st->rec.file && !st->saved[0]);

    assert(sdr_gain_request(st, -2));
    assert(tiku_sdr_app.pick(st, st->id, CMD_CONNECT) == 0);   /* disconnect */
    assert(!st->gain_queued && !st->gain_inflight);
    assert(st->state == SDR_STOPPING && st->fd >= 0 && !reclaimed);
    board_read(master, got, sizeof got);
    assert(strstr(got, "sdr stop\r"));
    {
        /* The spec still in flight finishes first: its prompt is not the
         * stop's, so the port stays open until "SDR stopped". */
        say(master, "\r\ntikuOS:/> ");
        ticks(st, &now, 2);
        assert(st->state == SDR_STOPPING && st->fd >= 0);
        say(master, "sdr stop\r\nSDR stopped\r\ntikuOS:/> ");
        ticks(st, &now, 2);
    }
    assert(st->state == SDR_RECLAIMING && reclaimed == 1 && st->fd < 0);
    /* Closed with the port; the note still says where the board went. */
    assert(!st->rec.file && strstr(st->saved, "Saved rec2.sdrlog: "));
    assert(!strcmp(st->note, "Returning c61 to the desktop..."));
    assert(file_has(rec2, "\n0.000 VIEW range 2396 2492\n"));
    tiku_sdr_app.board_said(st, TIKU_APP_BOARD_RECLAIMED, "c61");
    assert(st->state == SDR_IDLE && st->saved[0]);
    replay(st, &now, dir);
    opened_with(&services, dir);
    odd_files(st, &now, dir);
    tiku_sdr_app.stop(st);
    close(master);
    unlink(rec);
    unlink(rec2);
    assert(rmdir(dir) == 0);
    puts("test_sdr: ok");
    return 0;
}
