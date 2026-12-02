/* The terminal layer of consoleui for POSIX systems. See term.h.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE /* SIGWINCH and TIOCGWINSZ on macOS */

#include "term.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* ---- Code page 437. ---- */

/* The Unicode character of each code page 437 character. The control
 * characters have the glyphs that the PC video adapters show for them. */
static const uint16_t cp437[256] = {
    0x0020, 0x263a, 0x263b, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022,
    0x25d8, 0x25cb, 0x25d9, 0x2642, 0x2640, 0x266a, 0x266b, 0x263c,
    0x25ba, 0x25c4, 0x2195, 0x203c, 0x00b6, 0x00a7, 0x25ac, 0x21a8,
    0x2191, 0x2193, 0x2192, 0x2190, 0x221f, 0x2194, 0x25b2, 0x25bc,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
    0x0028, 0x0029, 0x002a, 0x002b, 0x002c, 0x002d, 0x002e, 0x002f,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
    0x0038, 0x0039, 0x003a, 0x003b, 0x003c, 0x003d, 0x003e, 0x003f,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047,
    0x0048, 0x0049, 0x004a, 0x004b, 0x004c, 0x004d, 0x004e, 0x004f,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057,
    0x0058, 0x0059, 0x005a, 0x005b, 0x005c, 0x005d, 0x005e, 0x005f,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067,
    0x0068, 0x0069, 0x006a, 0x006b, 0x006c, 0x006d, 0x006e, 0x006f,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077,
    0x0078, 0x0079, 0x007a, 0x007b, 0x007c, 0x007d, 0x007e, 0x2302,
    0x00c7, 0x00fc, 0x00e9, 0x00e2, 0x00e4, 0x00e0, 0x00e5, 0x00e7,
    0x00ea, 0x00eb, 0x00e8, 0x00ef, 0x00ee, 0x00ec, 0x00c4, 0x00c5,
    0x00c9, 0x00e6, 0x00c6, 0x00f4, 0x00f6, 0x00f2, 0x00fb, 0x00f9,
    0x00ff, 0x00d6, 0x00dc, 0x00a2, 0x00a3, 0x00a5, 0x20a7, 0x0192,
    0x00e1, 0x00ed, 0x00f3, 0x00fa, 0x00f1, 0x00d1, 0x00aa, 0x00ba,
    0x00bf, 0x2310, 0x00ac, 0x00bd, 0x00bc, 0x00a1, 0x00ab, 0x00bb,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    0x2555, 0x2563, 0x2551, 0x2557, 0x255d, 0x255c, 0x255b, 0x2510,
    0x2514, 0x2534, 0x252c, 0x251c, 0x2500, 0x253c, 0x255e, 0x255f,
    0x255a, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256c, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256b,
    0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590, 0x2580,
    0x03b1, 0x00df, 0x0393, 0x03c0, 0x03a3, 0x03c3, 0x00b5, 0x03c4,
    0x03a6, 0x0398, 0x03a9, 0x03b4, 0x221e, 0x03c6, 0x03b5, 0x2229,
    0x2261, 0x00b1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00f7, 0x2248,
    0x00b0, 0x2219, 0x00b7, 0x221a, 0x207f, 0x00b2, 0x25a0, 0x00a0,
};

/* Return the code page 437 character for the Unicode character u, or 0
 * when the code page does not have it. */
static int
from_unicode(unsigned u)
{
    if (u >= 0x20 && u < 0x7f)
        return (int)u;
    for (int i = 0x80; i < 256; i++)
        if (cp437[i] == u)
            return i;
    for (int i = 1; i < 0x20; i++)
        if (cp437[i] == u)
            return i;
    return 0;
}

/* ---- State. ---- */

static int is_open;     /* cui_term_open was called */
static int headless;    /* no terminal: no output, keys only from putkey */
static int cols = 80, rows = 25;
static uint16_t *screen; /* what the program wrote */
static uint16_t *shown;  /* what the terminal shows */
static int redraw;       /* the terminal must be drawn again */
static int cur_shown = -1; /* cursor visible on the terminal: 1, 0, -1 unknown */
static int cur_x = -1, cur_y = -1;
static int last_attr = -1;
static struct termios saved_tio;
static int have_tio;
static volatile sig_atomic_t resized;
static int mouse_on;

/* ---- Output. ---- */

static char *obuf;
static size_t olen, ocap;

/* Add n bytes to the output buffer. */
static void
out(const char *s, size_t n)
{
    if (olen + n > ocap) {
        size_t c = ocap ? ocap * 2 : 4096;
        while (c < olen + n)
            c *= 2;
        char *b = (char *)realloc(obuf, c);
        if (!b)
            return;
        obuf = b;
        ocap = c;
    }
    memcpy(obuf + olen, s, n);
    olen += n;
}

/* Add a string to the output buffer. */
static void
outs(const char *s)
{
    out(s, strlen(s));
}

/* Add a decimal number to the output buffer. */
static void
outn(unsigned n)
{
    char t[12];
    int i = sizeof t;
    do {
        t[--i] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    out(t + i, sizeof t - i);
}

/* Write the output buffer to the terminal. */
static void
outflush(void)
{
    size_t done = 0;
    while (done < olen) {
        ssize_t w = write(STDOUT_FILENO, obuf + done, olen - done);
        if (w < 0) {
            if (errno == EINTR || errno == EAGAIN)
                continue;
            break;
        }
        done += (size_t)w;
    }
    olen = 0;
}

/* Add the UTF-8 form of the Unicode character u to the output buffer. */
static void
oututf8(unsigned u)
{
    char t[3];
    if (u < 0x80) {
        t[0] = (char)u;
        out(t, 1);
    } else if (u < 0x800) {
        t[0] = (char)(0xc0 | u >> 6);
        t[1] = (char)(0x80 | (u & 0x3f));
        out(t, 2);
    } else {
        t[0] = (char)(0xe0 | u >> 12);
        t[1] = (char)(0x80 | (u >> 6 & 0x3f));
        t[2] = (char)(0x80 | (u & 0x3f));
        out(t, 3);
    }
}

/* The ANSI color of each of the 8 PC colors: black, blue, green, cyan,
 * red, magenta, brown and light gray. */
static const unsigned char ansi_color[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };

/* Add the SGR sequence for a text attribute. Bit 3 is a bright
 * foreground and bit 7 a bright background, as the DOS libraries turn
 * blinking off. */
static void
outattr(int attr)
{
    int fg = attr & 7, bg = attr >> 4 & 7;
    outs("\033[0;");
    outn((attr & 0x08 ? 90u : 30u) + ansi_color[fg]);
    outs(";");
    outn((attr & 0x80 ? 100u : 40u) + ansi_color[bg]);
    outs("m");
}

/* ---- Opening and closing. ---- */

/* Note that the terminal changed its size. */
static void
on_winch(int sig)
{
    (void)sig;
    resized = 1;
}

/* Put the terminal back and end the program for a signal that ends it. */
static void
on_fatal(int sig)
{
    cui_term_close();
    signal(sig, SIG_DFL);
    raise(sig);
}

/* Set cols and rows from the terminal, or from COLUMNS and LINES. */
static void
get_size(void)
{
    struct winsize ws;
    int c = 0, r = 0;
    if (!headless && ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        c = ws.ws_col;
        r = ws.ws_row;
    }
    if (c <= 0 && getenv("COLUMNS"))
        c = atoi(getenv("COLUMNS"));
    if (r <= 0 && getenv("LINES"))
        r = atoi(getenv("LINES"));
    cols = c > 0 ? (c > 255 ? 255 : c) : 80;
    rows = r > 0 ? (r > 255 ? 255 : r) : 25;
}

/* Open the terminal and set *pcols and *prows to its size. See term.h. */
int
cui_term_open(int *pcols, int *prows)
{
    if (!is_open) {
        const char *term = getenv("TERM");
        headless = getenv("CONSOLEUI_HEADLESS") || !isatty(STDIN_FILENO) ||
                   !isatty(STDOUT_FILENO);
        get_size();
        unsigned n = (unsigned)cols * rows;
        screen = (uint16_t *)calloc(n, sizeof *screen);
        shown = (uint16_t *)calloc(n, sizeof *shown);
        if (!screen || !shown)
            return -1;
        for (unsigned i = 0; i < n; i++)
            screen[i] = shown[i] = 0x0720;
        if (!headless) {
            if (tcgetattr(STDIN_FILENO, &saved_tio) == 0) {
                struct termios t = saved_tio;
                have_tio = 1;
                t.c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR |
                                         ICRNL | IXON);
                t.c_oflag &= ~(tcflag_t)OPOST;
                t.c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
                t.c_cflag |= CS8;
                t.c_cc[VMIN] = 1;
                t.c_cc[VTIME] = 0;
                tcsetattr(STDIN_FILENO, TCSAFLUSH, &t);
            }
            mouse_on = !getenv("CONSOLEUI_NOMOUSE") && term && strcmp(term, "dumb") != 0 &&
                       strcmp(term, "linux") != 0;
            /* The alternate screen, no automatic wrap, no cursor, mouse
             * reports in SGR form. */
            outs("\033[?1049h\033[?7l\033[?25l\033[0m\033[2J");
            if (mouse_on)
                outs("\033[?1000h\033[?1002h\033[?1006h");
            outflush();
            cur_shown = 0;
            redraw = 1;
            signal(SIGWINCH, on_winch);
            signal(SIGTERM, on_fatal);
            signal(SIGHUP, on_fatal);
            atexit(cui_term_close);
        }
        is_open = 1;
    }
    if (pcols)
        *pcols = cols;
    if (prows)
        *prows = rows;
    return 0;
}

/* Put the terminal back as it was before cui_term_open. */
void
cui_term_close(void)
{
    if (!is_open)
        return;
    if (!headless) {
        if (mouse_on)
            outs("\033[?1006l\033[?1002l\033[?1000l");
        outs("\033[0m\033[?7h\033[?25h\033[?1049l");
        outflush();
        if (have_tio)
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_tio);
    }
    is_open = 0;
}

/* Return 1 when the terminal is open. */
int cui_term_isopen(void) { return is_open; }

/* Return the screen of cells. Open the terminal first if it is not open. */
uint16_t *
cui_term_screen(void)
{
    if (!is_open)
        cui_term_open(0, 0);
    return screen;
}

/* ---- Drawing. ---- */

/* Send the cells that changed to the terminal, then put the cursor at
 * column x, row y, or hide it when that position is not on the screen. */
void
cui_term_flush(int x, int y)
{
    if (!is_open)
        return;
    unsigned n = (unsigned)cols * rows;
    if (headless) {
        memcpy(shown, screen, n * sizeof *shown);
        return;
    }
    int vis_cols = cols, vis_rows = rows;
    if (resized) {
        struct winsize ws;
        resized = 0;
        redraw = 1;
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col && ws.ws_row) {
            vis_cols = ws.ws_col < cols ? ws.ws_col : cols;
            vis_rows = ws.ws_row < rows ? ws.ws_row : rows;
        }
        outs("\033[0m\033[2J");
        last_attr = -1;
    }
    int px = -1, py = -1; /* where the terminal's cursor is */
    int moved = 0;        /* 1 when the terminal's cursor moved */
    for (int j = 0; j < vis_rows; j++)
        for (int i = 0; i < vis_cols; i++) {
            unsigned k = (unsigned)j * cols + i;
            uint16_t c = screen[k];
            if (!redraw && shown[k] == c)
                continue;
            shown[k] = c;
            /* Hide the cursor while the cells change. */
            if (cur_shown != 0) {
                outs("\033[?25l");
                cur_shown = 0;
            }
            moved = 1;
            if (px != i || py != j) {
                outs("\033[");
                outn((unsigned)j + 1);
                outs(";");
                outn((unsigned)i + 1);
                outs("H");
            }
            if ((c >> 8) != last_attr) {
                last_attr = c >> 8;
                outattr(last_attr);
            }
            oututf8(cp437[c & 0xff]);
            px = i + 1;
            py = j;
        }
    redraw = 0;
    int visible = x >= 0 && x < cols && y >= 0 && y < rows;
    if (!moved && cur_shown == visible && (!visible || (x == cur_x && y == cur_y))) {
        outflush(); /* nothing changed */
        return;
    }
    if (!visible && cur_shown != 0) {
        outs("\033[?25l");
        cur_shown = 0;
    }
    if (visible) {
        outs("\033[");
        outn((unsigned)y + 1);
        outs(";");
        outn((unsigned)x + 1);
        outs("H\033[?25h");
        cur_shown = 1;
    }
    cur_x = x;
    cur_y = y;
    outflush();
}

/* Return the cell at column x, row y that the last flush sent. */
uint16_t
cui_term_shown(int x, int y)
{
    if (!is_open || x < 0 || y < 0 || x >= cols || y >= rows)
        return 0;
    return shown[y * cols + x];
}

/* Flush the screen with the cursor where the last flush put it. */
static void
reflush(void)
{
    cui_term_flush(cur_x, cur_y);
}

/* ---- Time. ---- */

/* Return a clock in milliseconds. */
static uint64_t
now_ms(void)
{
#ifdef CLOCK_MONOTONIC
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
#else
    /* Older systems (for example NeXTSTEP) have only the time of day. */
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000u + (uint64_t)tv.tv_usec / 1000u;
#endif
}

/* Return the time since the first call, in BIOS clock ticks (18.2 each
 * second). */
uint32_t
cui_term_ticks(void)
{
    /* 1193180 / 65536 ticks each second. */
    return (uint32_t)(now_ms() * 1193180u / 65536000u);
}

/* ---- Keys. ---- */

#define QSIZE 64
static uint16_t queue[QSIZE];
static unsigned char qmods[QSIZE];
static unsigned qhead, qcount;
static unsigned last_mods;
static uint64_t last_key_ms;

static int mouse_x, mouse_y;
static unsigned mouse_buttons;
/* Presses and releases of the left and right buttons: counts and the
 * cell of the last one. */
static unsigned mcount[2][2];
static int mcx[2][2], mcy[2][2];

/* Put a key and its shift flags in the queue. */
static void
push(uint16_t key, unsigned mods)
{
    if (qcount == QSIZE)
        return;
    unsigned i = (qhead + qcount++) % QSIZE;
    queue[i] = key;
    qmods[i] = (unsigned char)mods;
}

/* The scan code of each ASCII character on a US keyboard, without the
 * shift key or with it. */
static unsigned char
scan_of(int c)
{
    static const char row1[] = "1234567890-=";
    static const char row1s[] = "!@#$%^&*()_+";
    static const char row2[] = "qwertyuiop[]";
    static const char row2s[] = "QWERTYUIOP{}";
    static const char row3[] = "asdfghjkl;'`";
    static const char row3s[] = "ASDFGHJKL:\"~";
    static const char row4[] = "\\zxcvbnm,./";
    static const char row4s[] = "|ZXCVBNM<>?";
    const char *p;
    if (c == ' ')
        return 0x39;
    if (c && (p = strchr(row1, c)))
        return (unsigned char)(0x02 + (p - row1));
    if (c && (p = strchr(row1s, c)))
        return (unsigned char)(0x02 + (p - row1s));
    if (c && (p = strchr(row2, c)))
        return (unsigned char)(0x10 + (p - row2));
    if (c && (p = strchr(row2s, c)))
        return (unsigned char)(0x10 + (p - row2s));
    if (c && (p = strchr(row3, c)))
        return (unsigned char)(0x1e + (p - row3));
    if (c && (p = strchr(row3s, c)))
        return (unsigned char)(0x1e + (p - row3s));
    if (c && (p = strchr(row4, c)))
        return (unsigned char)(0x2b + (p - row4));
    if (c && (p = strchr(row4s, c)))
        return (unsigned char)(0x2b + (p - row4s));
    return 0;
}

/* Return 1 when the ASCII character c needs the shift key. */
static int
shifted(int c)
{
    return (c >= 'A' && c <= 'Z') || (c && strchr("!@#$%^&*()_+{}:\"~|<>?", c));
}

/* The keys with no character, in the order of the special[] table. */
enum { K_F1, K_F2, K_F3, K_F4, K_F5, K_F6, K_F7, K_F8, K_F9, K_F10, K_F11, K_F12,
       K_HOME, K_UP, K_PGUP, K_LEFT, K_RIGHT, K_END, K_DOWN, K_PGDN, K_INS, K_DEL, K_N };

/* BIOS scan codes of those keys: alone, with Shift, with Ctrl, with Alt. */
static const unsigned char special[K_N][4] = {
    { 0x3b, 0x54, 0x5e, 0x68 }, { 0x3c, 0x55, 0x5f, 0x69 }, { 0x3d, 0x56, 0x60, 0x6a },
    { 0x3e, 0x57, 0x61, 0x6b }, { 0x3f, 0x58, 0x62, 0x6c }, { 0x40, 0x59, 0x63, 0x6d },
    { 0x41, 0x5a, 0x64, 0x6e }, { 0x42, 0x5b, 0x65, 0x6f }, { 0x43, 0x5c, 0x66, 0x70 },
    { 0x44, 0x5d, 0x67, 0x71 }, { 0x85, 0x87, 0x89, 0x8b }, { 0x86, 0x88, 0x8a, 0x8c },
    { 0x47, 0x47, 0x77, 0x97 }, { 0x48, 0x48, 0x8d, 0x98 }, { 0x49, 0x49, 0x84, 0x99 },
    { 0x4b, 0x4b, 0x73, 0x9b }, { 0x4d, 0x4d, 0x74, 0x9d }, { 0x4f, 0x4f, 0x75, 0x9f },
    { 0x50, 0x50, 0x91, 0xa0 }, { 0x51, 0x51, 0x76, 0xa1 }, { 0x52, 0x52, 0x92, 0xa2 },
    { 0x53, 0x53, 0x93, 0xa3 },
};

/* Queue the special key k with the xterm modifier number m (1 for none,
 * then 1 + the sum of 1 Shift, 2 Alt, 4 Ctrl). */
static void
push_special(int k, int m)
{
    unsigned mods = 0;
    int b = m > 1 ? m - 1 : 0;
    if (b & 1)
        mods |= CUI_SHIFT;
    if (b & 2)
        mods |= CUI_ALT;
    if (b & 4)
        mods |= CUI_CTRL;
    int col = mods & CUI_ALT ? 3 : mods & CUI_CTRL ? 2 : mods & CUI_SHIFT ? 1 : 0;
    push((uint16_t)(special[k][col] << 8), mods);
}

/* Queue the key for the byte c (an ASCII character or a control
 * character), with Alt when alt is set. */
static void
push_byte(int c, int alt)
{
    unsigned mods = alt ? CUI_ALT : 0;
    uint16_t key;
    if (c == 0x1b)
        key = alt ? 0x0100 : 0x011b;
    else if (c == 0x0d)
        key = alt ? 0x1c00 : 0x1c0d;
    else if (c == 0x0a)
        key = 0x1c0a, mods |= CUI_CTRL;
    else if (c == 0x09)
        key = alt ? 0xa500 : 0x0f09;
    else if (c == 0x7f || c == 0x08)
        key = alt ? 0x0e00 : 0x0e08;
    else if (c == 0)
        key = 0x0300, mods |= CUI_CTRL; /* Ctrl+@ */
    else if (c < 0x20) {
        /* Ctrl and a letter, or Ctrl and \ ] ^ _ */
        int base = c + 0x60;
        if (c >= 0x1c)
            base = "\\]^_"[c - 0x1c];
        key = (uint16_t)(scan_of(base) << 8 | (alt ? 0 : c));
        mods |= CUI_CTRL;
    } else if (alt) {
        unsigned char s;
        if (c >= '1' && c <= '9')
            s = (unsigned char)(0x78 + c - '1');
        else if (c == '0')
            s = 0x81;
        else if (c == '-')
            s = 0x82;
        else if (c == '=')
            s = 0x83;
        else
            s = scan_of(c);
        key = (uint16_t)(s << 8);
    } else {
        key = (uint16_t)(scan_of(c) << 8 | c);
        if (shifted(c))
            mods |= CUI_SHIFT;
    }
    push(key, mods);
}

/* ---- Reading the terminal. ---- */

static unsigned char in[512];
static size_t inlen;

/* Wait at most ms milliseconds (-1: no limit) for bytes from the terminal
 * and add the bytes to in[]. Return 1 when bytes came. */
static int
fill(int ms)
{
    if (headless || inlen >= sizeof in)
        return 0;
    struct pollfd p = { STDIN_FILENO, POLLIN, 0 };
    int r = poll(&p, 1, ms);
    if (r <= 0 || !(p.revents & POLLIN))
        return 0;
    ssize_t n = read(STDIN_FILENO, in + inlen, sizeof in - inlen);
    if (n <= 0)
        return 0;
    inlen += (size_t)n;
    return 1;
}

/* Remove n bytes from the start of in[]. */
static void
consume(unsigned n)
{
    memmove(in, in + n, inlen - n);
    inlen -= n;
}

/* Handle an SGR mouse report: button b, column x, row y (from 1), press
 * (M) or release (m). */
static void
mouse_report(int b, int x, int y, int press)
{
    mouse_x = x - 1;
    mouse_y = y - 1;
    if (b & 64)
        return; /* the wheel */
    unsigned bit = (b & 3) == 0 ? CUI_LEFT : (b & 3) == 2 ? CUI_RIGHT : 0;
    if (b & 32)
        return; /* motion */
    if (!bit)
        return;
    int i = bit == CUI_RIGHT, j = !press;
    mcount[i][j]++;
    mcx[i][j] = mouse_x;
    mcy[i][j] = mouse_y;
    if (press)
        mouse_buttons |= bit;
    else
        mouse_buttons &= ~bit;
}

/* Parse one key or mouse report at the start of in[]. Return the number
 * of bytes used, or 0 when the bytes are not complete yet. */
static unsigned
parse(int final)
{
    unsigned char c = in[0];
    if (c != 0x1b) {
        if (c < 0x80) {
            push_byte(c, 0);
            return 1;
        }
        /* UTF-8. */
        unsigned need = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1;
        if (inlen < need)
            return final ? 1 : 0;
        unsigned u = need == 2 ? (c & 0x1fu) : need == 3 ? (c & 0x0fu) : (c & 0x07u);
        for (unsigned i = 1; i < need; i++)
            u = u << 6 | (in[i] & 0x3fu);
        int ch = need > 1 ? from_unicode(u) : 0;
        if (ch)
            push((uint16_t)ch, 0);
        return need;
    }
    if (inlen < 2)
        return final ? (push_byte(0x1b, 0), 1) : 0;
    if (in[1] == 'O') {
        /* SS3: F1 to F4, and the cursor keys in application mode. */
        if (inlen < 3)
            return final ? (push_byte('O', 1), 2) : 0;
        switch (in[2]) {
        case 'P': push_special(K_F1, 1); break;
        case 'Q': push_special(K_F2, 1); break;
        case 'R': push_special(K_F3, 1); break;
        case 'S': push_special(K_F4, 1); break;
        case 'A': push_special(K_UP, 1); break;
        case 'B': push_special(K_DOWN, 1); break;
        case 'C': push_special(K_RIGHT, 1); break;
        case 'D': push_special(K_LEFT, 1); break;
        case 'H': push_special(K_HOME, 1); break;
        case 'F': push_special(K_END, 1); break;
        case 'M': push_byte(0x0d, 0); break;
        }
        return 3;
    }
    if (in[1] != '[') {
        /* Esc and a key: Alt and that key. */
        if (in[1] == 0x1b)
            return push_byte(0x1b, 0), 1;
        push_byte(in[1] < 0x80 ? in[1] : 0, 1);
        return 2;
    }
    /* CSI: ESC [ parameters final. */
    unsigned i = 2;
    int sgr = 0;
    if (i < inlen && (in[i] == '<' || in[i] == '?'))
        sgr = in[i++] == '<';
    int p[4] = { 0, 0, 0, 0 }, np = 0;
    for (; i < inlen; i++) {
        unsigned char d = in[i];
        if (d >= '0' && d <= '9') {
            if (np == 0)
                np = 1;
            if (np <= 4)
                p[np - 1] = p[np - 1] * 10 + (d - '0');
        } else if (d == ';') {
            if (np == 0)
                np = 1;
            np++;
        } else
            break;
    }
    if (i >= inlen)
        return final ? (push_byte('[', 1), 2) : 0;
    unsigned char f = in[i];
    unsigned used = i + 1;
    int m = np >= 2 ? p[1] : 1;
    if (sgr) {
        if (f == 'M' || f == 'm')
            mouse_report(p[0], p[1], p[2], f == 'M');
        return used;
    }
    switch (f) {
    case 'A': push_special(K_UP, m); break;
    case 'B': push_special(K_DOWN, m); break;
    case 'C': push_special(K_RIGHT, m); break;
    case 'D': push_special(K_LEFT, m); break;
    case 'H': push_special(K_HOME, m); break;
    case 'F': push_special(K_END, m); break;
    case 'P': push_special(K_F1, m); break;
    case 'Q': push_special(K_F2, m); break;
    case 'R': if (np >= 2 && p[0] != 1) break; /* a cursor report */
              push_special(K_F3, m); break;
    case 'S': push_special(K_F4, m); break;
    case 'Z': push(0x0f00, CUI_SHIFT); break;
    case '~':
        switch (p[0]) {
        case 1: case 7: push_special(K_HOME, m); break;
        case 2: push_special(K_INS, m); break;
        case 3: push_special(K_DEL, m); break;
        case 4: case 8: push_special(K_END, m); break;
        case 5: push_special(K_PGUP, m); break;
        case 6: push_special(K_PGDN, m); break;
        case 11: push_special(K_F1, m); break;
        case 12: push_special(K_F2, m); break;
        case 13: push_special(K_F3, m); break;
        case 14: push_special(K_F4, m); break;
        case 15: push_special(K_F5, m); break;
        case 17: push_special(K_F6, m); break;
        case 18: push_special(K_F7, m); break;
        case 19: push_special(K_F8, m); break;
        case 20: push_special(K_F9, m); break;
        case 21: push_special(K_F10, m); break;
        case 23: push_special(K_F11, m); break;
        case 24: push_special(K_F12, m); break;
        }
        break;
    }
    return used;
}

/* Read what the terminal sent, waiting at most ms milliseconds (-1: no
 * limit) for the first byte, and turn it into keys and mouse state. */
static void
pump(int ms)
{
    if (headless)
        return;
    fill(ms);
    while (inlen) {
        unsigned n = parse(0);
        if (!n) {
            /* Part of a sequence: wait a short time for the rest. A lone
             * Esc is the Esc key. */
            if (!fill(30))
                n = parse(1);
            else
                continue;
        }
        consume(n);
    }
}

/* Flush the screen and return 1 when a key is ready. */
int
cui_term_keyready(void)
{
    if (!is_open)
        cui_term_open(0, 0);
    reflush();
    pump(0);
    return qcount != 0;
}

/* Flush the screen, wait for a key and return it as a BIOS key code. */
uint16_t
cui_term_getkey(void)
{
    if (!is_open)
        cui_term_open(0, 0);
    reflush();
    while (!qcount) {
        if (headless)
            return 0x011b; /* no terminal and no key: Esc */
        pump(-1);
    }
    uint16_t k = queue[qhead];
    last_mods = qmods[qhead];
    last_key_ms = now_ms();
    qhead = (qhead + 1) % QSIZE;
    qcount--;
    return k;
}

/* Put a key at the end of the key queue. Return 0, or -1 when the queue
 * is full. */
int
cui_term_putkey(uint16_t key)
{
    if (qcount == QSIZE)
        return -1;
    push(key, 0);
    return 0;
}

/* Remove all keys from the key queue. */
void
cui_term_clearkeys(void)
{
    pump(0);
    qcount = 0;
}

/* Return the shift flags of the last key, for a short time after it. */
unsigned
cui_term_shift(void)
{
    /* The flags of a key stay for a quarter of a second. */
    if (last_mods && now_ms() - last_key_ms > 250)
        last_mods = 0;
    return last_mods;
}

/* Return 1 when the terminal sends mouse reports. */
int
cui_term_hasmouse(void)
{
    return is_open && mouse_on;
}

/* Set *x and *y to the cell under the mouse and return the buttons that
 * are down. */
unsigned
cui_term_mouse(int *x, int *y)
{
    pump(0);
    if (x)
        *x = mouse_x;
    if (y)
        *y = mouse_y;
    return mouse_buttons;
}

/* Return and reset the press or release count of a button. See term.h. */
unsigned
cui_term_mousecount(unsigned button, int release, int *x, int *y)
{
    pump(0);
    int i = button == CUI_RIGHT, j = release != 0;
    unsigned n = mcount[i][j];
    mcount[i][j] = 0;
    if (x)
        *x = mcx[i][j];
    if (y)
        *y = mcy[i][j];
    return n;
}

/* Flush the screen and wait for input for at most ms milliseconds. */
void
cui_term_idle(int ms)
{
    if (!is_open)
        return;
    reflush();
    if (headless) {
        struct timespec ts = { 0, (long)ms * 1000000L };
        nanosleep(&ts, 0);
        return;
    }
    pump(ms);
}

/* Ring the terminal's bell. */
void
cui_term_beep(void)
{
    if (is_open && !headless) {
        outs("\a");
        outflush();
    }
}
