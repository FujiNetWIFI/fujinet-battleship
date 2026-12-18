/* zxprobe -- Battleship's ZX Spectrum client on the FujiNet Go Spectrum
 * desktop's core (FUSE, the card's own firmware, the in-process FujiNet: the
 * player's own path, paced in real time), driven by a script of steps. After
 * the Hold'em client's support/zxspectrum/zxprobe.c.
 *
 * usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS
 *   OUTDIR gets config/ and data/ (the session's, fresh), probe.txt (the
 *   log) and what the steps write.
 * Env: MODEL (the machine for the whole run), NAME (the name appkey, "-" for
 * none), HELP=1 (leave the help unseen: the game shows it first), FONT (the
 * game's font, default support/zxspectrum/namco.fnt), SERVER_URL (for curl,
 * default http://127.0.0.1:8080).
 *
 * The prefs appkey always has debugFlag FFh: the tape then plays on
 * http://127.0.0.1:8080/ (src/main.c's localServer), the rig's own server.
 *
 * Steps, one a line (';' a comment):
 *   model NAME           16k 48k plus 128k plus2 plus2a plus3 (power cycles)
 *   boot                 CONFIG: the tape (imported to the SD) in slot 1, booted
 *   wait "TEXT" SECS     the screen (the ROM's and CONFIG's fonts, or the
 *                        game's) has TEXT, else FAIL; "A||B" waits for either
 *   row N "TEXT" SECS    the same, on screen row N only (the game's font)
 *   key NAME[+NAME] [S]  hold Spectrum keys (ENTER, SPACE, CAPS, SYM, A, 5...)
 *                        or the joystick (JUP JDOWN JLEFT JRIGHT JFIRE)
 *   sleep SECS
 *   status N SECS        the game's state (clientState) reaches status N
 *                        (1 placing, 10-13 playing, 99 over), else FAIL
 *   fire GAMES SECS [PREFIX]  on each of our turns, the cursor to a cell not
 *                        yet fired on and ENTER; at each game's end ENTER,
 *                        until GAMES games have ended, else FAIL; with
 *                        PREFIX, a picture at every 10th turn and each end
 *   shots N SECS [PREFIX]  the same for N of our turns, then on
 *   curl PATH            GET the rig server's PATH (e.g. /debugEndGame/1?...)
 *   myturn SECS          wait for our turn (and 1.5 s more), else FAIL
 *   record NAME          NAME.wav from now: the sound the SDL device would get
 *   stoprec              the recording ends
 *   state                the game's state, into probe.txt
 *   settle NAME SECS     how long the picture took to stop changing, from now
 *                        (a redraw's length): "SETTLE NAME s", FAIL past SECS
 *   keytime NAME KEY     hold KEY: the time to the picture's first change
 *   drawtime NAME KEY S  hold KEY ("-": none) and record the picture for S:
 *                        "DRAWTIME NAME" its first change and when it was
 *                        within 1% of its last (a redraw, blinks and all)
 *   shot NAME            NAME.ppm (zxprobe.sh makes it NAME.png)
 *   text                 the screen as text, into probe.txt
 *   peek SYM [N]         N bytes at the map's SYM
 *   poke SYM "TEXT"      TEXT and a NUL at the map's SYM
 *   gone SECS            the program's first bytes replaced (it was left)
 *   pass
 */
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "zxdebug.h"
#include "zxsession.h"

/* the host's lock (core/zx/host.c): the machine runs a frame holding it */
void zx_host_lock(void);
void zx_host_unlock(void);

static zxsession *sess;
static zxdebug *dbg;
static const char *outdir;
static FILE *logf_;
static double start_time;

/* ---- the map ----------------------------------------------------------------- */

typedef struct { char name[48]; int addr; } sym;
static sym syms[8192];
static int nsyms;

static void load_map(const char *path)
{
    FILE *file = fopen(path, "r");
    char line[512];
    if (!file) {
        fprintf(stderr, "zxprobe: %s: %s\n", path, strerror(errno));
        exit(2);
    }
    while (fgets(line, sizeof line, file) && nsyms < 8192) {
        char name[64];
        unsigned addr;
        if (sscanf(line, "%63s = $%x ;", name, &addr) == 2 && strlen(name) < 48) {
            strcpy(syms[nsyms].name, name);
            syms[nsyms].addr = (int)addr;
            nsyms++;
        }
    }
    fclose(file);
}

static int sym_addr(const char *name)
{
    for (int idx = 0; idx < nsyms; idx++)
        if (!strcmp(syms[idx].name, name))
            return syms[idx].addr;
    return -1;
}

/* ---- little things ----------------------------------------------------------- */

static double now_s(void)
{
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return spec.tv_sec + spec.tv_nsec / 1e9;
}

static void sleep_ms(int msecs)
{
    struct timespec spec = {msecs / 1000, (long)(msecs % 1000) * 1000000L};
    nanosleep(&spec, NULL);
}

static void logp(const char *fmt, ...)
{
    va_list args;
    fprintf(logf_, "%8.2f ", now_s() - start_time);
    va_start(args, fmt);
    vfprintf(logf_, fmt, args);
    va_end(args);
    fputc('\n', logf_);
    fflush(logf_);
}

static uint8_t peek(int addr)
{
    uint8_t value = 0;
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, &value, 1);
    return value;
}

/* ---- the screen as text: the ROM's and CONFIG's fonts (the session's), or
 * the game's (support/zxspectrum/namco.fnt: 96 glyphs from 20h) ------------------ */

static uint8_t font[96][8];
static int have_font;

static void load_font(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file) {
        have_font = fread(font, 1, sizeof font, file) == sizeof font;
        fclose(file);
    }
}

/* screen row ROWNUM in the game's font, '.' for a cell that is no glyph */
static void game_row(const uint8_t *bitmap, int rownum, char *row)
{
    int last = -1;
    for (int col = 0; col < 32; col++) {
        uint8_t cell[8];
        char chr = '.';
        int blank = 1;
        for (int line = 0; line < 8; line++) {
            cell[line] = bitmap[((rownum & 0x18) << 8) | (line << 8) | ((rownum & 7) << 5) | col];
            if (cell[line])
                blank = 0;
        }
        if (blank)
            chr = ' ';
        else
            for (int glyph = 1; glyph < 96 && have_font; glyph++) {
                int same = 1;
                for (int line = 0; line < 8; line++)
                    same &= cell[line] == font[glyph][line];
                if (same) {
                    chr = (char)(0x20 + glyph);
                    break;
                }
            }
        row[col] = chr;
        if (chr != ' ')
            last = col;
    }
    row[last + 1] = 0;
}

static void game_text(char *out, int outsz)
{
    uint8_t bitmap[6144];
    int len = 0;
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, bitmap, sizeof bitmap);
    for (int rownum = 0; rownum < 24; rownum++) {
        char row[33];
        game_row(bitmap, rownum, row);
        len += snprintf(out + len, outsz > len ? outsz - len : 0, "%s\n", row);
    }
}

/* text, or any of "A||B||C" */
static int has_any(const char *buf, const char *text)
{
    char one[256];
    const char *part = text;
    for (;;) {
        const char *bar = strstr(part, "||");
        int len = bar ? (int)(bar - part) : (int)strlen(part);
        if (len > 255)
            len = 255;
        memcpy(one, part, (size_t)len);
        one[len] = 0;
        if (len && strstr(buf, one))
            return 1;
        if (!bar)
            return 0;
        part = bar + 2;
    }
}

static int screen_has(const char *text)
{
    static char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    if (has_any(buf, text))
        return 1;
    game_text(buf, sizeof buf);
    return has_any(buf, text);
}

static int row_has(int rownum, const char *text)
{
    uint8_t bitmap[6144];
    char row[33];
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, bitmap, sizeof bitmap);
    game_row(bitmap, rownum, row);
    return has_any(row, text);
}

static void print_screen(void)
{
    char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    logp("---- screen (ROM, CONFIG) ----\n%s----", buf);
    game_text(buf, sizeof buf);
    logp("---- screen (the game's) ----\n%s----", buf);
}

static int wait_text(const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (screen_has(text))
            return 1;
        sleep_ms(100);
    }
    return screen_has(text);
}

static int wait_row(int rownum, const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (row_has(rownum, text))
            return 1;
        sleep_ms(100);
    }
    return row_has(rownum, text);
}

/* ---- keys -------------------------------------------------------------------------- */

static int key_target(const char *name)
{
    static const char *const joy[ZX_JOY_PER_PORT] = {"JUP", "JDOWN", "JLEFT", "JRIGHT", "JFIRE"};
    if (!strcmp(name, "CAPS"))
        return ZX_TARGET_CAPS_SHIFT;
    if (!strcmp(name, "SYM"))
        return ZX_TARGET_SYMBOL_SHIFT;
    for (int action = 0; action < ZX_JOY_PER_PORT; action++)
        if (!strcmp(name, joy[action]))
            return ZX_TARGET_JOY(0, action);
    for (int krow = 0; krow < ZX_KEY_ROWS; krow++)
        for (int kcol = 0; kcol < ZX_KEY_COLS; kcol++) {
            const char *keyname = zx_key_name(krow, kcol);
            if (keyname && !strcmp(keyname, name))
                return ZX_TARGET_KEY(krow, kcol);
        }
    return -1;
}

/* "CAPS+6" into targets[] (at most 3); returns how many */
static int key_targets(const char *names, int *targets)
{
    char buf[64];
    int count = 0;
    snprintf(buf, sizeof buf, "%s", names);
    for (char *keyname = buf; keyname && count < 3;) {
        char *plus = strchr(keyname, '+');
        if (plus)
            *plus = 0;
        targets[count] = key_target(keyname);
        if (targets[count] < 0) {
            logp("no key %s", keyname);
            return -1;
        }
        count++;
        keyname = plus ? plus + 1 : NULL;
    }
    return count;
}

static void hold(const int *targets, int count, int down)
{
    if (down)
        for (int idx = 0; idx < count; idx++)
            zxsession_press(sess, targets[idx], 1);
    else
        for (int idx = count - 1; idx >= 0; idx--)
            zxsession_press(sess, targets[idx], 0);
}

static void press(const char *names, double secs)
{
    int targets[3], count = key_targets(names, targets);
    if (count < 0)
        return;
    hold(targets, count, 1);
    sleep_ms((int)(secs * 1000));
    hold(targets, count, 0);
    sleep_ms(100);
}

/* ---- pictures ------------------------------------------------------------------------ */

static void shot(const char *name)
{
    static uint32_t pixels[ZXSESSION_FB_MAX_WIDTH * ZXSESSION_FB_MAX_HEIGHT];
    uint64_t serial = 0;
    int width, height;
    char path[1024];
    zxsession_copy_frame(sess, pixels, &serial);
    zxsession_frame_size(sess, &width, &height);
    snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
    FILE *file = fopen(path, "wb");
    if (!file)
        return;
    fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int idx = 0; idx < width * height; idx++) {
        unsigned char rgb[3] = {(unsigned char)(pixels[idx] >> 16), (unsigned char)(pixels[idx] >> 8),
                                (unsigned char)pixels[idx]};
        fwrite(rgb, 1, 3, file);
    }
    fclose(file);
    logp("SHOT %s", name);
}

/* the picture's memory (bitmap and attributes), to see it change */
static void screen_mem(uint8_t *mem)
{
    zx_host_lock();
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, mem, 6912);
    zx_host_unlock();
}

static uint8_t pic_was[6912], pic_now[6912];

/* from now until the picture has stood still for a second: the time of its
 * last change, -1 if it never stood still within secs */
static double settle(double secs)
{
    const double still = 1.0;
    double start = now_s(), last = start;
    screen_mem(pic_was);
    while (now_s() - start < secs) {
        sleep_ms(10);
        screen_mem(pic_now);
        if (memcmp(pic_was, pic_now, sizeof pic_was)) {
            last = now_s();
            memcpy(pic_was, pic_now, sizeof pic_was);
        } else if (now_s() - last >= still)
            return last - start;
    }
    return -1;
}

/* KEYS held: the time from going down to the picture's first change, -1 if
 * none within 2 s */
static double keytime(const char *names)
{
    int targets[3], count = key_targets(names, targets);
    double start, got = -1;
    if (count < 0)
        return -1;
    screen_mem(pic_was);
    start = now_s();
    hold(targets, count, 1);
    while (now_s() - start < 2) {
        screen_mem(pic_now);
        if (memcmp(pic_was, pic_now, sizeof pic_was)) {
            got = now_s() - start;
            break;
        }
        sleep_ms(2);
    }
    sleep_ms(150);
    hold(targets, count, 0);
    return got;
}

/* KEYS held (or "-" for none) and the picture recorded every 20 ms for SECS:
 * when it first changed, and when it was within 1% (bytes) of where it ended:
 * a redraw's length, with a blinking cursor or mark in it */
static int drawtime(const char *names, double secs, double *first, double *done)
{
    int frames = (int)(secs * 50) + 1, count = 0, targets[3], ntargets = 0;
    uint8_t *shots = malloc((size_t)frames * 6912);
    double *when = malloc((size_t)frames * sizeof *when), start;
    if (!shots || !when)
        return 0;
    if (strcmp(names, "-") && (ntargets = key_targets(names, targets)) < 0)
        return 0;
    screen_mem(pic_was);
    start = now_s();
    if (ntargets)
        hold(targets, ntargets, 1);
    while (count < frames && now_s() - start < secs) {
        screen_mem(shots + (size_t)count * 6912);
        when[count++] = now_s() - start;
        if (ntargets && now_s() - start > 0.15) {
            hold(targets, ntargets, 0);
            ntargets = 0;
        }
        sleep_ms(20);
    }
    if (ntargets)
        hold(targets, ntargets, 0);
    *first = *done = -1;
    const uint8_t *last = shots + (size_t)(count - 1) * 6912;
    for (int idx = 0; idx < count; idx++) {
        const uint8_t *pic = shots + (size_t)idx * 6912;
        int diff = 0;
        if (*first < 0 && memcmp(pic, pic_was, 6912))
            *first = when[idx];
        for (int byte = 0; byte < 6912; byte++)
            diff += pic[byte] != last[byte];
        if (*first >= 0 && diff <= 6912 / 100) {
            *done = when[idx];
            break;
        }
    }
    free(shots);
    free(when);
    return 1;
}

/* ---- sound: what the session would give the SDL device, into a WAV ---------------- */

static pthread_t rec_thread;
static volatile int rec_on;
static FILE *rec_file;
static long rec_frames;

static void put16(FILE *file, unsigned value)
{
    fputc(value & 255, file);
    fputc(value >> 8 & 255, file);
}

static void put32(FILE *file, unsigned long value)
{
    put16(file, value & 0xFFFF);
    put16(file, value >> 16);
}

static void wav_header(FILE *file, long frames)
{
    fseek(file, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, file);
    put32(file, 36 + (unsigned long)frames * 4);
    fwrite("WAVEfmt ", 1, 8, file);
    put32(file, 16);
    put16(file, 1);
    put16(file, 2);
    put32(file, ZXSESSION_AUDIO_RATE);
    put32(file, ZXSESSION_AUDIO_RATE * 4);
    put16(file, 4);
    put16(file, 16);
    fwrite("data", 1, 4, file);
    put32(file, (unsigned long)frames * 4);
}

/* 10 ms at a time, paced by the clock, as the SDL device pulls it */
static void *recorder(void *unused)
{
    float buf[480 * 2];
    double next = now_s();
    (void)unused;
    while (rec_on) {
        zxsession_render_audio(sess, buf, 480);
        for (int idx = 0; idx < 480 * 2; idx++) {
            float val = buf[idx] < -1 ? -1 : buf[idx] > 1 ? 1 : buf[idx];
            put16(rec_file, (unsigned)(int16_t)(val * 32767));
        }
        rec_frames += 480;
        next += 0.010;
        double wait = next - now_s();
        if (wait > 0)
            sleep_ms((int)(wait * 1000));
    }
    return NULL;
}

static int record_start(const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.wav", outdir, name);
    if (rec_on || !(rec_file = fopen(path, "wb")))
        return 0;
    wav_header(rec_file, 0);
    rec_frames = 0;
    rec_on = 1;
    if (pthread_create(&rec_thread, NULL, recorder, NULL)) {
        rec_on = 0;
        fclose(rec_file);
        return 0;
    }
    logp("RECORD %s", name);
    return 1;
}

static void record_stop(void)
{
    if (!rec_on)
        return;
    rec_on = 0;
    pthread_join(rec_thread, NULL);
    wav_header(rec_file, rec_frames);
    fclose(rec_file);
    logp("RECORDED %.1f s", rec_frames / (double)ZXSESSION_AUDIO_RATE);
}

/* ---- the game's state (src/misc.h's Game, in the ClientState union) ------------------- */

#define G_PLAYERS       0
#define G_STATUS        34
#define G_ACTIVE        36
#define G_PLAYER0       49
#define P_SIZE          115     /* name[9], playerStatus, gamefield[100], shipsLeft[5] */
#define P_STATUS        9
#define P_FIELD         10

static uint8_t game[G_PLAYER0 + 4 * P_SIZE];

static int read_game(void)
{
    int addr = sym_addr("_clientState");
    if (addr < 0)
        return 0;
    zx_host_lock();
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, game, sizeof game);
    zx_host_unlock();
    return 1;
}

static void log_state(void)
{
    char prompt[34];
    read_game();
    memcpy(prompt, game + 1, 33);
    prompt[33] = 0;
    logp("STATE players %d status %d active %d \"%s\"", game[G_PLAYERS], game[G_STATUS],
         (int8_t)game[G_ACTIVE], prompt);
}

static int wait_status(int want, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (read_game() && game[G_STATUS] == want)
            return 1;
        sleep_ms(200);
    }
    return 0;
}

/* the first cell from START that some opponent still in has not been fired on */
static int open_cell(int start)
{
    int players = game[G_PLAYERS] > 4 ? 4 : game[G_PLAYERS];
    for (int step = 0; step < 100; step++) {
        int cell = (start + step) % 100;
        for (int who = 1; who < players; who++) {
            const uint8_t *player = game + G_PLAYER0 + who * P_SIZE;
            if (player[P_STATUS] == 0 && player[P_FIELD + cell] == 0)
                return cell;
        }
    }
    return -1;
}

static void tap(const char *names)
{
    press(names, 0.06);
    sleep_ms(40);
}

static int fire(int games, int maxturns, double secs, const char *prefix)
{
    double end = now_s() + secs;
    int ended = 0, turns = 0, was_over = 0, next = 0;
    int posx = sym_addr("_posX"), posy = sym_addr("_posY");
    char name[128];
    if (posx < 0 || posy < 0) {
        logp("no _posX/_posY in the map");
        return 0;
    }
    while (now_s() < end && ended < games && (!maxturns || turns < maxturns)) {
        if (!read_game()) {
            logp("no _clientState in the map");
            return 0;
        }
        int status = game[G_STATUS], over = status == 99;
        if (over && !was_over) {
            ended++;
            logp("FIRE game %d ended after %d turns", ended, turns);
            /* the winner's fleet, the band and the jingle: a key before the
             * game waits for one is cleared */
            sleep_ms(8000);
            print_screen();
            if (prefix && *prefix) {
                snprintf(name, sizeof name, "%s-over-%d", prefix, ended);
                shot(name);
            }
            /* then the server starts the next round 10 s on, at a poll */
            for (int presses = 0; presses < 12; presses++) {
                press("ENTER", 0.15);
                sleep_ms(5000);
                read_game();
                if (game[G_STATUS] != 99)
                    break;
            }
            logp("FIRE after game %d: status %d", ended, game[G_STATUS]);
            was_over = game[G_STATUS] == 99;
            continue;
        }
        was_over = over;
        if (status >= 10 && status <= 13 && (int8_t)game[G_ACTIVE] == 0) {
            int cell = open_cell(next);
            if (cell < 0) {
                sleep_ms(500);
                continue;
            }
            sleep_ms(600);              /* (the turn's animations, then the cursor's loop) */
            int curx = peek(posx), cury = peek(posy), tries = 0;
            while ((curx != cell % 10 || cury != cell / 10) && tries++ < 30) {
                tap(curx != cell % 10 ? "CAPS+8" : "CAPS+6");
                curx = peek(posx);
                cury = peek(posy);
            }
            press("ENTER", 0.1);
            turns++;
            next = cell + 7;            /* (the shots spread about the board) */
            if (prefix && *prefix && turns % 10 == 0) {
                sleep_ms(1500);
                snprintf(name, sizeof name, "%s-turn-%d", prefix, turns);
                shot(name);
            }
            /* until it is no longer our turn (or the shot was refused) */
            for (int waits = 0; waits < 100; waits++) {
                sleep_ms(100);
                read_game();
                if ((int8_t)game[G_ACTIVE] != 0 || game[G_STATUS] < 10 || game[G_STATUS] > 13)
                    break;
            }
            continue;
        }
        sleep_ms(200);
    }
    logp("FIRE %d turns, %d games", turns, ended);
    return maxturns ? turns >= maxturns : ended >= games;
}

/* ---- booting the tape from CONFIG ------------------------------------------------------- */

/* the tape's program block (the fourth: header, loader, header, code): its
 * first and last bytes, to know it has loaded and that it has gone, and
 * where it goes */
static uint8_t image_tail[32], image_head[32];
static int image_at, image_end;
static char tap_name[64];

static int read_tap(const char *path)
{
    FILE *file = fopen(path, "rb");
    uint8_t len[2], hdr[18];
    int block = 0;
    const char *slash = strrchr(path, '/');
    snprintf(tap_name, sizeof tap_name, "%s", slash ? slash + 1 : path);
    if (!file)
        return 0;
    while (fread(len, 1, 2, file) == 2) {
        long size = len[0] | len[1] << 8;
        if (block == 2 && size == 19 && fread(hdr, 1, 18, file) == 18) {
            image_at = hdr[14] | hdr[15] << 8;      /* (flag, type, name, length, then the start) */
            fseek(file, 1, SEEK_CUR);
            block++;
            continue;
        }
        if (block == 3) {
            int flag = fgetc(file), good;
            long bytes = size - 2;
            if (fread(image_head, 1, sizeof image_head, file) != sizeof image_head) {
                fclose(file);
                return 0;
            }
            fseek(file, bytes - (long)sizeof image_tail - (long)sizeof image_head, SEEK_CUR);
            good = flag == 0xFF && bytes > (long)sizeof image_tail &&
                   fread(image_tail, 1, sizeof image_tail, file) == sizeof image_tail;
            image_end = image_at + (int)bytes;
            fclose(file);
            return good;
        }
        fseek(file, size, SEEK_CUR);
        block++;
    }
    fclose(file);
    return 0;
}

static void appkeys(void);

static int boot(void)
{
    /* CONFIG's host 1 (the SD), the tape, slot 1, boot */
    if (!wait_text("Host Slots", 40))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text(tap_name, 30))
        return 0;
    sleep_ms(3000);
    /* the bar (a yellow paper) on row 3, the tape's, under the list's header:
     * a key while CONFIG still reads the folder is lost */
    for (int tries = 0;; tries++) {
        uint8_t row2 = peek(0x5800 + 2 * 32 + 1), row3 = peek(0x5800 + 3 * 32 + 1);
        if (((row3 >> 3) & 7) == 6 && ((row2 >> 3) & 7) != 6)
            break;
        if (tries == 8)
            return 0;
        press("CAPS+6", 0.15);
        sleep_ms(1000);
    }
    press("ENTER", 0.15);
    if (!wait_text("Put it in which slot?", 20))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("Back to the hosts", 20))
        return 0;
    appkeys();                          /* (now: CONFIG reads the slot's file again by its place in the list) */
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    if (!wait_text("Boot slot 1", 20))
        return 0;
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    /* the program is in once the block's last bytes are (the tape loads in order) */
    for (int tries = 0; tries < 900; tries++) {
        uint8_t have[32];
        sleep_ms(100);
        zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)(image_end - (int)sizeof have), have, sizeof have);
        if (!memcmp(have, image_tail, sizeof have)) {
            sleep_ms(500);
            return 1;
        }
    }
    return 0;
}

/* the lobby's name appkey (creator 1, app 1, key 0) from NAME ("-": none)
 * and the game's prefs,
 * written once the tape is in slot 1 (a FujiNet/ folder would come first in
 * the list, and CONFIG takes the slot's file by its place) */
static void appkeys(void)
{
    const char *sdpath = zxsession_sd_path(sess);
    const char *name = getenv("NAME");
    char path[1024];
    FILE *file;
    snprintf(path, sizeof path, "%s/FujiNet", sdpath);
    mkdir(path, 0755);
    if (!name || strcmp(name, "-")) {
        snprintf(path, sizeof path, "%s/FujiNet/00010100.key", sdpath);
        if ((file = fopen(path, "w"))) {
            fputs(name ? name : "Zed", file);
            fclose(file);
        }
    }
    /* Battleship's prefs (creator E41Ch, app 5, key 0; src/misc.h PrefsStruct):
     * debugFlag FFh = the local server; the help seen unless HELP=1 */
    snprintf(path, sizeof path, "%s/FujiNet/e41c0500.key", sdpath);
    if ((file = fopen(path, "wb"))) {
        uint8_t prefs[24] = {0};
        const char *help = getenv("HELP");
        prefs[0] = 0xFF;
        prefs[1] = help && !strcmp(help, "1") ? 0 : 1;
        fwrite(prefs, 1, sizeof prefs, file);
        fclose(file);
    }
}

/* ---- steps ------------------------------------------------------------------------------ */

static void arg_text(const char *from, char *out, int outsz)
{
    while (*from == ' ' || *from == '\t')
        from++;
    int quoted = *from == '"', len = 0;
    if (quoted)
        from++;
    while (*from && len < outsz - 1 &&
           (quoted ? *from != '"' : (*from != ' ' && *from != '\t' && *from != '\n')))
        out[len++] = *from++;
    out[len] = 0;
}

static const char *after_text(const char *from)
{
    while (*from == ' ' || *from == '\t')
        from++;
    if (*from == '"') {
        from++;
        while (*from && *from != '"')
            from++;
        if (*from)
            from++;
    } else
        while (*from && *from != ' ' && *from != '\t')
            from++;
    return from;
}

static int machine_by_name(const char *name)
{
    static const char *const names[ZX_MACHINE_COUNT] = {"16k", "48k", "plus", "128k",
                                                        "plus2", "plus2a", "plus3"};
    for (int idx = 0; idx < ZX_MACHINE_COUNT; idx++)
        if (!strcmp(name, names[idx]))
            return idx;
    return -1;
}

static int run(const char *steps)
{
    FILE *file = fopen(steps, "r");
    char line[512];
    int lineno = 0;
    if (!file) {
        logp("FAIL: %s: %s", steps, strerror(errno));
        return 1;
    }
    while (fgets(line, sizeof line, file)) {
        char *step = line, text[256];
        lineno++;
        while (*step == ' ' || *step == '\t')
            step++;
        if (!*step || *step == ';' || *step == '\n')
            continue;
        step[strcspn(step, "\n")] = 0;
        logp("> %s", step);
        if (!strncmp(step, "model", 5)) {
            arg_text(step + 5, text, sizeof text);
            int machine = machine_by_name(text);
            if (machine < 0) {
                logp("FAIL line %d: no machine %s", lineno, text);
                return 1;
            }
            zxsession_set_int(sess, "machine", machine);
            zxsession_restart(sess);
        } else if (!strncmp(step, "boot", 4)) {
            if (!boot()) {
                logp("FAIL line %d: no boot", lineno);
                print_screen();
                return 1;
            }
            logp("booted");
        } else if (!strncmp(step, "wait", 4)) {
            arg_text(step + 4, text, sizeof text);
            double secs = atof(after_text(step + 4));
            if (!wait_text(text, secs)) {
                logp("FAIL line %d: no \"%s\" after %.0f s", lineno, text, secs);
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "row", 3)) {
            char *rest = step + 3;
            int rownum = (int)strtol(rest, &rest, 10);
            arg_text(rest, text, sizeof text);
            double secs = atof(after_text(rest));
            if (!wait_row(rownum, text, secs)) {
                logp("FAIL line %d: no \"%s\" on row %d after %.0f s", lineno, text, rownum, secs);
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "key ", 4)) {
            arg_text(step + 3, text, sizeof text);
            double secs = atof(after_text(step + 3));
            press(text, secs > 0 ? secs : 0.15);
        } else if (!strncmp(step, "sleep", 5))
            sleep_ms((int)(atof(step + 5) * 1000));
        else if (!strncmp(step, "status", 6)) {
            int want = 0;
            double secs = 60;
            sscanf(step + 6, "%d %lf", &want, &secs);
            if (!wait_status(want, secs)) {
                logp("FAIL line %d: no status %d after %.0f s", lineno, want, secs);
                log_state();
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "fire", 4)) {
            int games = 1;
            double secs = 600;
            char prefix[64] = "";
            sscanf(step + 4, "%d %lf %63s", &games, &secs, prefix);
            if (!fire(games, 0, secs, prefix)) {
                logp("FAIL line %d: fewer than %d games in %.0f s", lineno, games, secs);
                log_state();
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "shots", 5)) {
            int count = 1;
            double secs = 600;
            char prefix[64] = "";
            sscanf(step + 5, "%d %lf %63s", &count, &secs, prefix);
            if (!fire(1000, count, secs, prefix)) {
                logp("FAIL line %d: fewer than %d shots in %.0f s", lineno, count, secs);
                log_state();
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "curl", 4)) {
            char cmd[600], code[16] = "";
            const char *url = getenv("SERVER_URL");
            arg_text(step + 4, text, sizeof text);
            snprintf(cmd, sizeof cmd, "curl -s -o /dev/null -w '%%{http_code}' '%s%s'",
                     url ? url : "http://127.0.0.1:8080", text);
            FILE *pipe = popen(cmd, "r");
            if (pipe) {
                if (!fgets(code, sizeof code, pipe))
                    code[0] = 0;
                pclose(pipe);
            }
            logp("CURL %s -> %s", text, code);
        } else if (!strncmp(step, "myturn", 6)) {
            double secs = atof(step + 6), end = now_s() + (secs > 0 ? secs : 120);
            int mine = 0;
            while (!mine && now_s() < end) {
                read_game();
                mine = game[G_STATUS] >= 10 && game[G_STATUS] <= 13 && (int8_t)game[G_ACTIVE] == 0;
                if (!mine)
                    sleep_ms(200);
            }
            if (!mine) {
                logp("FAIL line %d: not our turn", lineno);
                log_state();
                return 1;
            }
            sleep_ms(1500);             /* (into the cursor's loop) */
        } else if (!strncmp(step, "record", 6)) {
            arg_text(step + 6, text, sizeof text);
            if (!record_start(text)) {
                logp("FAIL line %d: no recording", lineno);
                return 1;
            }
        } else if (!strncmp(step, "stoprec", 7)) {
            record_stop();
        } else if (!strncmp(step, "state", 5)) {
            log_state();
        } else if (!strncmp(step, "settle", 6)) {
            arg_text(step + 6, text, sizeof text);
            double secs = atof(after_text(step + 6)), took = settle(secs > 0 ? secs : 30);
            if (took < 0) {
                logp("FAIL line %d: %s never settled", lineno, text);
                return 1;
            }
            logp("SETTLE %s %.2f s", text, took);
        } else if (!strncmp(step, "keytime", 7)) {
            char name[64];
            sscanf(step + 7, "%63s", name);
            arg_text(step + 7 + 1 + strlen(name), text, sizeof text);
            logp("KEYTIME %s %.3f s", name, keytime(text));
        } else if (!strncmp(step, "drawtime", 8)) {
            char name[64], keys[64];
            double secs = 5, first, done;
            if (sscanf(step + 8, "%63s %63s %lf", name, keys, &secs) < 2 ||
                !drawtime(keys, secs, &first, &done)) {
                logp("FAIL line %d: drawtime", lineno);
                return 1;
            }
            logp("DRAWTIME %s first change %.3f s, 99%% at %.3f s", name, first, done);
        } else if (!strncmp(step, "shot", 4)) {
            arg_text(step + 4, text, sizeof text);
            shot(text);
        } else if (!strncmp(step, "text", 4))
            print_screen();
        else if (!strncmp(step, "peek", 4)) {
            char name[64], hex[256];
            int count = 1, addr, len = 0;
            if (sscanf(step + 4, "%63s %d", name, &count) < 1 || (addr = sym_addr(name)) < 0) {
                logp("FAIL line %d: no symbol", lineno);
                return 1;
            }
            for (int idx = 0; idx < count && idx < 64; idx++)
                len += snprintf(hex + len, sizeof hex - (size_t)len, "%02X ", peek(addr + idx));
            logp("PEEK %s: %s", name, hex);
        } else if (!strncmp(step, "poke", 4)) {
            char name[64];
            const char *rest = step + 4;
            int addr;
            while (*rest == ' ')
                rest++;
            if (sscanf(rest, "%63s", name) != 1 || (addr = sym_addr(name)) < 0) {
                logp("FAIL line %d: no symbol", lineno);
                return 1;
            }
            arg_text(rest + strlen(name), text, sizeof text);
            zx_host_lock();
            for (int idx = 0; idx <= (int)strlen(text); idx++)
                zxdebug_write(dbg, ZX_SPACE_CPU, (uint32_t)(addr + idx), (uint8_t)text[idx]);
            zx_host_unlock();
        } else if (!strncmp(step, "gone", 4)) {
            /* the program's first bytes no longer there: something else runs */
            double secs = atof(step + 4), end = now_s() + (secs > 0 ? secs : 60);
            uint8_t have[32];
            int gone = 0;
            while (!gone && now_s() < end) {
                zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)image_at, have, sizeof have);
                gone = memcmp(have, image_head, sizeof have) != 0;
                sleep_ms(100);
            }
            if (!gone) {
                logp("FAIL line %d: the program is still in", lineno);
                print_screen();
                return 1;
            }
            logp("GONE");
        } else if (!strncmp(step, "pass", 4))
            break;
        else {
            logp("FAIL line %d: what is \"%s\"?", lineno, step);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS\n");
        return 2;
    }
    outdir = argv[1];
    load_map(argv[2]);
    const char *tap = argv[3], *lib = argv[4], *steps = argv[5];
    if (!read_tap(tap)) {
        fprintf(stderr, "zxprobe: %s: no program block\n", tap);
        return 2;
    }
    char cfg[1024], dat[1024], path[1024];
    mkdir(outdir, 0755);
    snprintf(cfg, sizeof cfg, "%s/config", outdir);
    snprintf(dat, sizeof dat, "%s/data", outdir);
    {   /* a fresh session each run: CONFIG lists the SD's files by place */
        char cmd[2200];
        snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", cfg, dat);
        if (system(cmd) != 0)
            return 2;
    }
    mkdir(cfg, 0755);
    mkdir(dat, 0755);
    snprintf(path, sizeof path, "%s/probe.txt", outdir);
    logf_ = fopen(path, "w");
    if (!logf_)
        return 2;
    {
        const char *fontpath = getenv("FONT");
        load_font(fontpath ? fontpath : "support/zxspectrum/namco.fnt");
    }

    zxsession_paths paths = {cfg, dat, lib, NULL};
    sess = zxsession_new(&paths);
    if (!sess)
        return 1;
    zxsession_start_opts opts;
    zxsession_default_opts(sess, &opts);
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    start_time = now_s();
    if (zxsession_start(sess, &opts) != 0) {
        logp("FAIL: %s", zxsession_last_error(sess));
        return 1;
    }
    dbg = zxsession_debugger(sess);
    {
        char dest[1024];
        if (zxsession_import_to_sd(sess, tap, dest, sizeof dest) != 0) {
            logp("FAIL: %s: %s", tap, zxsession_last_error(sess));
            return 1;
        }
        logp("imported %s", dest);
    }
    {   /* MODEL: the machine for the whole run (a power cycle before the steps) */
        const char *model = getenv("MODEL");
        if (model && *model) {
            int machine = machine_by_name(model);
            if (machine < 0) {
                logp("FAIL: no machine %s", model);
                return 1;
            }
            zxsession_set_int(sess, "machine", machine);
            zxsession_restart(sess);
            logp("model %s", model);
        }
    }
    int status = run(steps);
    record_stop();
    logp(status ? "FAIL" : "PASS");
    fclose(logf_);
    _exit(status);                      /* (the session's threads: no teardown wait) */
}
