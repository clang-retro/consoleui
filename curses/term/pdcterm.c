/* PDCurses */

/* The terminal port of PDCurses for consoleui. It draws into the screen of
 * the terminal layer (term/term.h) as the DOS port draws into video
 * memory, and it reads the BIOS key codes that the terminal layer makes.
 *
 * The key table and the key handling come from the DOS port of PDCurses,
 * which is in the public domain. The rest is new code:
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#define _POSIX_C_SOURCE 200809L

#include "pdcterm.h"
#include "../common/acs437.h"

#include <stdlib.h>
#include <time.h>

/* ---- The screen. ---- */

static int cur_row, cur_col;  /* the cursor */
static int cur_vis = 1;       /* its visibility: 0, 1 or 2 */
static int cols = 80, rows = 25;

/* The PC color of each curses color, and the curses color of each PC
 * color. */
short pdc_curstoreal[16];
static const short realtocurs[16] =
{
    COLOR_BLACK, COLOR_BLUE, COLOR_GREEN, COLOR_CYAN, COLOR_RED,
    COLOR_MAGENTA, COLOR_YELLOW, COLOR_WHITE, COLOR_BLACK + 8,
    COLOR_BLUE + 8, COLOR_GREEN + 8, COLOR_CYAN + 8, COLOR_RED + 8,
    COLOR_MAGENTA + 8, COLOR_YELLOW + 8, COLOR_WHITE + 8
};

/* Send the screen and the cursor to the terminal. */
static void flush(void)
{
    if (cur_vis)
        cui_term_flush(cur_col, cur_row);
    else
        cui_term_flush(-1, -1);
}

/* Move the cursor to (row, col). The terminal gets it at the next
 * update. */
void PDC_gotoyx(int row, int col)
{
    cur_row = row;
    cur_col = col;
}

/* Return the PC text attribute for a curses attribute, as the DOS port
 * does it. */
static unsigned char pc_attr(attr_t attr)
{
    short fore, back;

    pair_content(PAIR_NUMBER(attr), &fore, &back);
    if (attr & A_BOLD)
        fore |= 8;
    if (attr & A_BLINK)
        back |= 8;
    fore = pdc_curstoreal[fore & 15];
    back = pdc_curstoreal[back & 15];
    if (attr & A_REVERSE)
        return (unsigned char)(back | (fore << 4));
    return (unsigned char)(fore | (back << 4));
}

/* Copy len characters of a line of curscr to the screen of the terminal
 * layer, at row lineno and column x. */
void PDC_transform_line(int lineno, int x, int len, const chtype *srcp)
{
    uint16_t *line = cui_term_screen() + lineno * cols;
    int j;

    for (j = 0; j < len && x + j < cols; j++)
    {
        chtype ch = srcp[j];
        unsigned char a = pc_attr(ch & (A_ATTRIBUTES ^ A_ALTCHARSET));

        if (ch & A_ALTCHARSET && !(ch & 0xff80))
            ch = acs_map[ch & 0x7f];
        line[x + j] = (uint16_t)(a << 8 | (ch & 0xff));
    }
}

/* Send the changes to the terminal at the end of a refresh. */
void PDC_doupdate(void)
{
    flush();
}

/* Return the number of columns of the screen. */
int PDC_get_columns(void)
{
    cui_term_open(&cols, &rows);
    return cols;
}

/* Return the number of rows of the screen. */
int PDC_get_rows(void)
{
    cui_term_open(&cols, &rows);
    return rows;
}

/* Return the cursor shape, in the BIOS form. */
int PDC_get_cursor_mode(void)
{
    return 0x0607;
}

/* Set the cursor's visibility: 0 hidden, 1 normal, 2 very visible. Return
 * the visibility before. */
int PDC_curs_set(int visibility)
{
    int ret = cur_vis;

    cur_vis = visibility;
    if (SP)
        SP->visibility = visibility;
    flush();
    return ret;
}

/* Set the window title of the terminal. */
void PDC_set_title(const char *title)
{
    (void)title;
}

/* A_BLINK always gives a bright background: blinking text is off. */
int PDC_set_blink(bool blinkon)
{
    if (!SP)
        return ERR;
    if (SP->color_started)
        COLORS = 16;
    SP->termattrs &= ~A_BLINK;
    return blinkon ? ERR : OK;
}

/* A_BOLD always gives a bright foreground. */
int PDC_set_bold(bool boldon)
{
    return boldon ? ERR : OK;
}

/* Open the terminal. */
int PDC_scr_open(void)
{
    int i;

    for (i = 0; i < 16; i++)
        pdc_curstoreal[realtocurs[i]] = i;
    if (cui_term_open(&cols, &rows) != 0)
        return ERR;
    SP->orig_attr = FALSE;
    SP->mouse_wait = PDC_CLICK_PERIOD;
    SP->audible = TRUE;
    SP->mono = FALSE;
    SP->termattrs = A_COLOR | A_REVERSE;
    SP->orig_cursor = 0x0607;
    SP->_preserve = FALSE;
    return OK;
}

/* Close the terminal: endwin(). */
void PDC_scr_close(void)
{
    reset_shell_mode();
    cui_term_close();
}

/* Free what PDC_scr_open made. */
void PDC_scr_free(void)
{
}

/* A terminal keeps its own size. */
int PDC_resize_screen(int nlines, int ncols)
{
    return (nlines == rows || nlines == 0) && (ncols == cols || ncols == 0) ? OK : ERR;
}

/* Go back to curses after a shell escape: open the terminal again. */
void PDC_reset_prog_mode(void)
{
    if (!cui_term_isopen())
    {
        cui_term_open(&cols, &rows);
        if (curscr)
            curscr->_clear = TRUE;
    }
}

/* Leave curses for a shell escape (def_shell_mode, endwin). */
void PDC_reset_shell_mode(void)
{
}

/* The terminal has no screen modes to save. */
void PDC_restore_screen_mode(int i)
{
    (void)i;
}

/* The terminal has no screen modes to save. */
void PDC_save_screen_mode(int i)
{
    (void)i;
}

/* The terminal's palette cannot be changed. */
bool PDC_can_change_color(void)
{
    return FALSE;
}

/* Return the color of the 16 PC colors, as the VGA shows them. */
int PDC_color_content(short color, short *red, short *green, short *blue)
{
    int c = pdc_curstoreal[color & 15];
    int lo = (c & 8) ? 333 : 0, hi = (c & 8) ? 1000 : 667;

    *red = (c & 4) ? hi : lo;
    *green = (c & 2) ? hi : lo;
    *blue = (c & 1) ? hi : lo;
    if (c == 6) /* brown */
        *green = 333;
    return OK;
}

/* The terminal's palette cannot be changed. */
int PDC_init_color(short color, short red, short green, short blue)
{
    (void)color;
    (void)red;
    (void)green;
    (void)blue;
    return ERR;
}

/* ---- Time and sound. ---- */

/* Ring the terminal's bell. */
void PDC_beep(void)
{
    cui_term_beep();
}

/* Wait ms milliseconds, with the screen up to date. */
void PDC_napms(int ms)
{
    struct timespec ts;

    flush();
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, 0);
}

/* Return the name of the port. */
const char *PDC_sysname(void)
{
    return "consoleui terminal";
}

/* ---- Keys and the mouse. ---- */

static short key_table[] =
{
    -1,             ALT_ESC,        -1,             0,
    -1,             -1,             -1,             -1,
    -1,             -1,             -1,             -1,
    -1,             -1,             ALT_BKSP,       KEY_BTAB,
    ALT_Q,          ALT_W,          ALT_E,          ALT_R,
    ALT_T,          ALT_Y,          ALT_U,          ALT_I,
    ALT_O,          ALT_P,          ALT_LBRACKET,   ALT_RBRACKET,
    ALT_ENTER,      -1,             ALT_A,          ALT_S,
    ALT_D,          ALT_F,          ALT_G,          ALT_H,
    ALT_J,          ALT_K,          ALT_L,          ALT_SEMICOLON,
    ALT_FQUOTE,     ALT_BQUOTE,     -1,             ALT_BSLASH,
    ALT_Z,          ALT_X,          ALT_C,          ALT_V,
    ALT_B,          ALT_N,          ALT_M,          ALT_COMMA,
    ALT_STOP,       ALT_FSLASH,     -1,             ALT_PADSTAR,
    -1,             -1,             -1,             KEY_F(1),
    KEY_F(2),       KEY_F(3),       KEY_F(4),       KEY_F(5),
    KEY_F(6),       KEY_F(7),       KEY_F(8),       KEY_F(9),
    KEY_F(10),      -1,             -1,             KEY_HOME,
    KEY_UP,         KEY_PPAGE,      ALT_PADMINUS,   KEY_LEFT,
    KEY_B2,         KEY_RIGHT,      ALT_PADPLUS,    KEY_END,
    KEY_DOWN,       KEY_NPAGE,      KEY_IC,         KEY_DC,
    KEY_F(13),      KEY_F(14),      KEY_F(15),      KEY_F(16),
    KEY_F(17),      KEY_F(18),      KEY_F(19),      KEY_F(20),
    KEY_F(21),      KEY_F(22),      KEY_F(25),      KEY_F(26),
    KEY_F(27),      KEY_F(28),      KEY_F(29),      KEY_F(30),
    KEY_F(31),      KEY_F(32),      KEY_F(33),      KEY_F(34),
    KEY_F(37),      KEY_F(38),      KEY_F(39),      KEY_F(40),
    KEY_F(41),      KEY_F(42),      KEY_F(43),      KEY_F(44),
    KEY_F(45),      KEY_F(46),      -1,             CTL_LEFT,
    CTL_RIGHT,      CTL_END,        CTL_PGDN,       CTL_HOME,
    ALT_1,          ALT_2,          ALT_3,          ALT_4,
    ALT_5,          ALT_6,          ALT_7,          ALT_8,
    ALT_9,          ALT_0,          ALT_MINUS,      ALT_EQUAL,
    CTL_PGUP,       KEY_F(11),      KEY_F(12),      KEY_F(23),
    KEY_F(24),      KEY_F(35),      KEY_F(36),      KEY_F(47),
    KEY_F(48),      CTL_UP,         CTL_PADMINUS,   CTL_PADCENTER,
    CTL_PADPLUS,    CTL_DOWN,       CTL_INS,        CTL_DEL,
    CTL_TAB,        CTL_PADSLASH,   CTL_PADSTAR,    ALT_HOME,
    ALT_UP,         ALT_PGUP,       -1,             ALT_LEFT,
    -1,             ALT_RIGHT,      -1,             ALT_END,
    ALT_DOWN,       ALT_PGDN,       ALT_INS,        ALT_DEL,
    ALT_PADSLASH,   ALT_TAB,        ALT_PADENTER,   -1
};

static bool mouse_enabled;
static struct {unsigned short pressed, released;} button[3];
static int mouse_x, mouse_y, old_mx = -1, old_my = -1;
static unsigned mouse_down;
static bool mouse_event;

/* The terminal layer's button for curses buttons 1, 2 and 3. */
static const unsigned button_map[3] = {CUI_LEFT, 0, CUI_RIGHT};

/* Keys are raw already: nothing to change. */
void PDC_set_keyboard_binary(bool on)
{
    (void)on;
}

/* Return TRUE when a key or a mouse event is waiting. */
bool PDC_check_key(void)
{
    int i;

    flush();
    if (cui_term_keyready())
        return TRUE;
    if (!mouse_enabled)
        return FALSE;
    mouse_event = FALSE;
    mouse_down = cui_term_mouse(&mouse_x, &mouse_y);
    for (i = 0; i < 3; i++)
    {
        int x, y;

        button[i].pressed = button[i].released = 0;
        if (!button_map[i])
            continue;
        button[i].pressed = (unsigned short)
            cui_term_mousecount(button_map[i], 0, &x, &y);
        button[i].released = (unsigned short)
            cui_term_mousecount(button_map[i], 1, &x, &y);
        if (button[i].pressed || button[i].released)
            mouse_event = TRUE;
    }
    if (!mouse_event && mouse_down &&
        (mouse_x != old_mx || mouse_y != old_my))
        mouse_event = TRUE;
    return mouse_event;
}

/* Return KEY_MOUSE with SP->mouse_status set for the mouse event that
 * PDC_check_key found. */
static int mouse_key(void)
{
    int i;
    bool moved = TRUE;

    memset(&SP->mouse_status, 0, sizeof(SP->mouse_status));
    SP->key_code = TRUE;
    for (i = 0; i < 3; i++)
    {
        if (button[i].pressed)
            SP->mouse_status.button[i] =
                button[i].released ? BUTTON_CLICKED : BUTTON_PRESSED;
        else if (button[i].released)
            SP->mouse_status.button[i] = BUTTON_RELEASED;
        if (button[i].pressed || button[i].released)
        {
            SP->mouse_status.changes |= (1 << i);
            moved = FALSE;
        }
    }
    if (moved)
    {
        SP->mouse_status.changes = PDC_MOUSE_MOVED;
        for (i = 0; i < 3; i++)
            if (button_map[i] && (mouse_down & button_map[i]))
            {
                SP->mouse_status.button[i] = BUTTON_MOVED;
                SP->mouse_status.changes |= (1 << i);
            }
    }
    SP->mouse_status.x = mouse_x;
    SP->mouse_status.y = mouse_y;
    old_mx = mouse_x;
    old_my = mouse_y;
    mouse_event = FALSE;
    return KEY_MOUSE;
}

/* Return the next key or mouse event, as the DOS port does it from the
 * BIOS key code. */
int PDC_get_key(void)
{
    int key, scan;
    unsigned shift;
    uint16_t k;

    SP->key_modifiers = 0;
    if (mouse_event)
        return mouse_key();
    k = cui_term_getkey();
    shift = cui_term_shift();
    key = k & 0xff;
    scan = k >> 8;

    if (shift & CUI_SHIFT)
        SP->key_modifiers |= PDC_KEY_MODIFIER_SHIFT;
    if (shift & CUI_CTRL)
        SP->key_modifiers |= PDC_KEY_MODIFIER_CONTROL;
    if (shift & CUI_ALT)
        SP->key_modifiers |= PDC_KEY_MODIFIER_ALT;

    if (scan == 0x1c && key == 0x0a)    /* ^Enter */
        key = CTL_ENTER;
    else if (key == 0x00 || (key == 0xe0 && scan > 53 && scan != 86))
        key = (scan > 0xa7) ? -1 : key_table[scan];

    if (shift & CUI_SHIFT)
    {
        switch (key)
        {
        case KEY_HOME:  key = KEY_SHOME; break;
        case KEY_UP:    key = KEY_SUP; break;
        case KEY_PPAGE: key = KEY_SPREVIOUS; break;
        case KEY_LEFT:  key = KEY_SLEFT; break;
        case KEY_RIGHT: key = KEY_SRIGHT; break;
        case KEY_END:   key = KEY_SEND; break;
        case KEY_DOWN:  key = KEY_SDOWN; break;
        case KEY_NPAGE: key = KEY_SNEXT; break;
        case KEY_IC:    key = KEY_SIC; break;
        case KEY_DC:    key = KEY_SDC; break;
        }
    }

    SP->key_code = ((unsigned)key >= 256);
    return key;
}

/* Remove the keys that are waiting: flushinp(). */
void PDC_flushinp(void)
{
    cui_term_clearkeys();
}

/* Return TRUE when the terminal sends mouse reports. */
bool PDC_has_mouse(void)
{
    return cui_term_hasmouse() != 0;
}

/* Turn mouse events on or off, for mousemask(). */
int PDC_mouse_set(void)
{
    mouse_enabled = SP->_trap_mbe && cui_term_hasmouse();
    return (mouse_enabled || !SP->_trap_mbe) ? OK : ERR;
}

/* Modifier keys alone are not reported: a terminal does not send them. */
int PDC_modifiers_set(void)
{
    return OK;
}
