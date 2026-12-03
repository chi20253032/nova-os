/* NOVA OS GUI: framebuffer desktop, window manager, terminal, themes.
 * Themes: "NOVA Modern" (dark, rounded, translucent-look) and
 * "Classic Mode" (blue/classic colour scheme reminiscent of older
 * desktop systems; no trademarked names, logos or artwork are used). */
#include "nova.h"
#include "font.h"

int theme_classic = 0;

#define MAXW 1024
#define MAXH 768
static uint32 backbuf[MAXW * MAXH];
static int SW, SH; /* screen w/h */

#define RGB(r, g, b) ((uint32)(r) << 16 | (uint32)(g) << 8 | (uint32)(b))
static uint32 blend(uint32 a, uint32 b, int alpha) { /* alpha 0..255 of a */
    int r = (((a >> 16) & 0xFF) * alpha + ((b >> 16) & 0xFF) * (255 - alpha)) / 255;
    int g = (((a >> 8) & 0xFF) * alpha + ((b >> 8) & 0xFF) * (255 - alpha)) / 255;
    int bl = ((a & 0xFF) * alpha + (b & 0xFF) * (255 - alpha)) / 255;
    return RGB(r, g, bl);
}
static uint32 lerp(uint32 a, uint32 b, int t, int max) {
    return blend(b, a, max ? (t * 255) / max : 0);
}

/* ---------- drawing primitives (back buffer) ---------- */
static void putpixel(int x, int y, uint32 c) {
    if (x >= 0 && x < SW && y >= 0 && y < SH) backbuf[y * SW + x] = c;
}
static uint32 getpixel(int x, int y) {
    if (x >= 0 && x < SW && y >= 0 && y < SH) return backbuf[y * SW + x];
    return 0;
}
static void fill_rect(int x, int y, int w, int h, uint32 c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) putpixel(i, j, c);
}
static int isqrt(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
static void fill_rect_round(int x, int y, int w, int h, int r, uint32 c) {
    for (int j = 0; j < h; j++) {
        int inset = 0;
        if (j < r) { int d = r - j; inset = r - (int)isqrt(r * r - d * d); }
        if (j >= h - r) { int d = j - (h - r) + 1; inset = r - (int)isqrt(r * r - d * d); }
        fill_rect(x + inset, y + j, w - 2 * inset, 1, c);
    }
}
static void draw_rect_outline(int x, int y, int w, int h, uint32 c) {
    fill_rect(x, y, w, 1, c); fill_rect(x, y + h - 1, w, 1, c);
    fill_rect(x, y, 1, h, c); fill_rect(x + w - 1, y, 1, h, c);
}
static void draw_char(int x, int y, char ch, uint32 fg, uint32 bg, int use_bg) {
    int idx = (ch >= 32 && ch <= 126) ? ch - 32 : '?' - 32;
    for (int row = 0; row < 16; row++) {
        uint8 bits = font8x16[idx][row];
        for (int col = 0; col < 8; col++) {
            if (bits & (0x80 >> col)) putpixel(x + col, y + row, fg);
            else if (use_bg) putpixel(x + col, y + row, bg);
        }
    }
}
static void draw_text(int x, int y, const char *s, uint32 fg) {
    while (*s) { draw_char(x, y, *s++, fg, 0, 0); x += 8; }
}
static void draw_text_bg(int x, int y, const char *s, uint32 fg, uint32 bg) {
    while (*s) { draw_char(x, y, *s++, fg, bg, 1); x += 8; }
}
static void draw_text_scaled(int x, int y, const char *s, uint32 fg, int scale) {
    while (*s) {
        int idx = (*s >= 32 && *s <= 126) ? *s - 32 : '?' - 32;
        for (int row = 0; row < 16; row++) {
            uint8 bits = font8x16[idx][row];
            for (int col = 0; col < 8; col++)
                if (bits & (0x80 >> col))
                    fill_rect(x + col * scale, y + row * scale, scale, scale, fg);
        }
        x += 8 * scale;
        s++;
    }
}
static void fb_flush(void) {
    uint8 *dst = (uint8 *)fb.addr;
    if (fb.bpp == 32) {
        for (int y = 0; y < SH; y++)
            memcpy(dst + y * fb.pitch, &backbuf[y * SW], SW * 4);
    } else { /* 24bpp fallback */
        for (int y = 0; y < SH; y++) {
            uint8 *row = dst + y * fb.pitch;
            for (int x = 0; x < SW; x++) {
                uint32 c = backbuf[y * SW + x];
                row[x * 3 + 0] = c & 0xFF;
                row[x * 3 + 1] = (c >> 8) & 0xFF;
                row[x * 3 + 2] = (c >> 16) & 0xFF;
            }
        }
    }
}

/* ---------- theme ---------- */
struct theme {
    uint32 wall_top, wall_bottom, wall_band;
    uint32 taskbar, taskbar_text, start_btn;
    uint32 win_bg, win_title, win_title_text, win_text, win_border;
    uint32 btn, btn_text, accent, input_bg;
    int rounded;
};
static struct theme th;
static void theme_apply(void) {
    if (!theme_classic) { /* NOVA Modern */
        th.wall_top = RGB(24, 28, 56); th.wall_bottom = RGB(72, 44, 110); th.wall_band = RGB(72, 44, 110);
        th.taskbar = RGB(16, 18, 28); th.taskbar_text = RGB(230, 234, 245); th.start_btn = RGB(38, 120, 200);
        th.win_bg = RGB(34, 38, 54); th.win_title = RGB(48, 58, 96); th.win_title_text = RGB(235, 240, 255);
        th.win_text = RGB(225, 230, 242); th.win_border = RGB(90, 200, 255);
        th.btn = RGB(52, 62, 92); th.btn_text = RGB(235, 240, 255);
        th.accent = RGB(90, 200, 255); th.input_bg = RGB(22, 25, 38);
        th.rounded = 10;
    } else { /* Classic Mode */
        th.wall_top = RGB(58, 123, 213); th.wall_bottom = RGB(126, 184, 247); th.wall_band = RGB(92, 168, 74);
        th.taskbar = RGB(33, 100, 216); th.taskbar_text = RGB(255, 255, 255); th.start_btn = RGB(58, 158, 77);
        th.win_bg = RGB(236, 233, 216); th.win_title = RGB(0, 88, 230); th.win_title_text = RGB(255, 255, 255);
        th.win_text = RGB(20, 20, 20); th.win_border = RGB(8, 50, 140);
        th.btn = RGB(236, 233, 216); th.btn_text = RGB(20, 20, 20);
        th.accent = RGB(0, 88, 230); th.input_bg = RGB(255, 255, 255);
        th.rounded = 4;
    }
}

/* ---------- windows ---------- */
enum { WIN_TERM, WIN_INFO, WIN_SETTINGS };
struct window {
    int x, y, w, h, open, type;
    char title[24];
};
static struct window wins[3];
static int zorder[3] = { 0, 1, 2 }; /* bottom -> top indices into wins[] */
static void bring_front(int wi) {
    int pos = 0;
    for (int i = 0; i < 3; i++) if (zorder[i] == wi) pos = i;
    for (int i = pos; i < 2; i++) zorder[i] = zorder[i + 1];
    zorder[2] = wi;
}
static int focused(void) {
    for (int i = 2; i >= 0; i--) if (wins[zorder[i]].open) return zorder[i];
    return -1;
}

/* ---------- terminal ---------- */
#define TERM_LINES 40
#define TERM_COLS 62
static char term_lines[TERM_LINES][TERM_COLS];
static int term_nlines;
static char term_input[56];
static int term_len;
static void term_puts(const char *s) {
    if (term_nlines >= TERM_LINES) {
        for (int i = 0; i < TERM_LINES - 1; i++) strcpy(term_lines[i], term_lines[i + 1]);
        term_nlines = TERM_LINES - 1;
    }
    int i = 0;
    while (s[i] && i < TERM_COLS - 1) { term_lines[term_nlines][i] = s[i]; i++; }
    term_lines[term_nlines][i] = 0;
    term_nlines++;
}
static void fmt2(char *buf, int v) { /* two digits */
    buf[0] = '0' + (v / 10) % 10; buf[1] = '0' + v % 10; buf[2] = 0;
}
static void term_command(char *line) {
    /* split cmd / rest */
    char *sp = line;
    while (*sp && *sp != ' ') sp++;
    char rest[56];
    if (*sp) { strcpy(rest, sp + 1); *sp = 0; } else rest[0] = 0;
    char buf[80];
    if (strcmp(line, "help") == 0) {
        term_puts("Commands:");
        term_puts(" help      this list");
        term_puts(" about     about NOVA OS");
        term_puts(" clear     clear terminal");
        term_puts(" mode modern | mode classic");
        term_puts(" time      current time (RTC)");
        term_puts(" mem       memory usage");
        term_puts(" uptime    seconds since boot");
        term_puts(" threads   scheduler counters");
        term_puts(" ls        list RAM files");
        term_puts(" cat <f>   show a RAM file");
        term_puts(" touch <f> create a RAM file");
        term_puts(" echo <t>  print text");
    } else if (strcmp(line, "about") == 0) {
        term_puts("NOVA OS - original kernel in C + asm.");
        term_puts("GUI desktop with Modern / Classic modes.");
    } else if (strcmp(line, "clear") == 0) {
        term_nlines = 0;
    } else if (strcmp(line, "mode") == 0) {
        if (strcmp(rest, "classic") == 0) { theme_classic = 1; theme_apply(); term_puts("Classic Mode on."); }
        else if (strcmp(rest, "modern") == 0) { theme_classic = 0; theme_apply(); term_puts("NOVA Modern on."); }
        else term_puts("Usage: mode modern | mode classic");
    } else if (strcmp(line, "time") == 0) {
        int h, m, s; rtc_read(&h, &m, &s);
        char hh[3], mm[3], ss[3]; fmt2(hh, h); fmt2(mm, m); fmt2(ss, s);
        strcpy(buf, "Time: "); strcat2(buf, hh); strcat2(buf, ":"); strcat2(buf, mm); strcat2(buf, ":"); strcat2(buf, ss);
        term_puts(buf);
    } else if (strcmp(line, "mem") == 0) {
        char n[24];
        strcpy(buf, "Total KB: "); uitoa(pmm_total_kb(), n); strcat2(buf, n);
        term_puts(buf);
        strcpy(buf, "Free  KB: "); uitoa(pmm_free_kb(), n); strcat2(buf, n);
        term_puts(buf);
    } else if (strcmp(line, "uptime") == 0) {
        char n[24]; strcpy(buf, "Uptime (s): "); uitoa(uptime_seconds(), n); strcat2(buf, n); term_puts(buf);
    } else if (strcmp(line, "threads") == 0) {
        char n[24];
        strcpy(buf, "Worker A: "); uitoa(counter_a, n); strcat2(buf, n); term_puts(buf);
        strcpy(buf, "Worker B: "); uitoa(counter_b, n); strcat2(buf, n); term_puts(buf);
    } else if (strcmp(line, "ls") == 0) {
        for (int i = 0; i < RAMFS_MAX_FILES; i++) {
            if (ramfs_files[i].used) {
                char n[24];
                strcpy(buf, ramfs_files[i].name); strcat2(buf, "  (");
                uitoa(ramfs_files[i].size, n); strcat2(buf, n); strcat2(buf, " bytes)");
                term_puts(buf);
            }
        }
    } else if (strcmp(line, "cat") == 0) {
        struct ramfs_file *f = ramfs_find(rest);
        if (f) term_puts(f->data); else term_puts("No such file.");
    } else if (strcmp(line, "touch") == 0) {
        if (rest[0] && ramfs_create(rest) >= 0) term_puts("Created.");
        else term_puts("Cannot create (exists/full/bad name).");
    } else if (strcmp(line, "echo") == 0) {
        term_puts(rest);
    } else if (line[0] == 0) {
        /* empty */
    } else {
        term_puts("Unknown command. Type 'help'.");
    }
}

/* ---------- desktop ---------- */
static int start_open;
static int dragging = -1, drag_dx, drag_dy;
static uint8 prev_buttons;
static int dirty = 1;

static void draw_wallpaper(void) {
    int band_y = theme_classic ? SH - SH / 4 : SH;
    for (int y = 0; y < SH; y++) {
        uint32 c;
        if (y >= band_y) c = lerp(th.wall_band, RGB(40, 90, 30), y - band_y, SH - band_y);
        else c = lerp(th.wall_top, th.wall_bottom, y, band_y);
        fill_rect(0, y, SW, 1, c);
    }
    draw_text_scaled(28, 26, "NOVA OS", RGB(255, 255, 255), 3);
    draw_text(28, 82, theme_classic ? "Classic Mode desktop" : "NOVA Modern desktop", RGB(255, 255, 255));
    /* desktop icons */
    const char *labels[3] = { "Terminal", "Sys Info", "Settings" };
    for (int i = 0; i < 3; i++) {
        int ix = 30, iy = 130 + i * 86;
        fill_rect_round(ix, iy, 52, 40, 8, blend(th.accent, getpixel(ix, iy), 170));
        draw_rect_outline(ix, iy, 52, 40, RGB(255, 255, 255));
        draw_text(ix + 26 - (int)strlen(labels[i]) * 4, iy + 48, labels[i], RGB(255, 255, 255));
    }
}
static void draw_window_frame(struct window *w, int is_focused) {
    uint32 border = is_focused ? th.win_border : RGB(120, 120, 120);
    if (th.rounded > 4) {
        fill_rect_round(w->x - 2, w->y - 2, w->w + 4, w->h + 4, th.rounded, border);
        fill_rect_round(w->x, w->y, w->w, w->h, th.rounded, th.win_bg);
        uint32 tc = is_focused ? th.win_title : blend(th.win_title, th.win_bg, 120);
        /* title bar with slightly translucent look in Modern mode */
        if (!theme_classic) tc = blend(tc, th.wall_bottom, 200);
        fill_rect_round(w->x, w->y, w->w, 28, th.rounded, tc);
        fill_rect(w->x, w->y + 20, w->w, 8, tc);
    } else {
        fill_rect(w->x - 2, w->y - 2, w->w + 4, w->h + 4, border);
        fill_rect(w->x, w->y, w->w, w->h, th.win_bg);
        uint32 tc = is_focused ? th.win_title : RGB(130, 140, 160);
        fill_rect(w->x, w->y, w->w, 28, tc);
    }
    draw_text(w->x + 10, w->y + 6, w->title, th.win_title_text);
    /* close button */
    int cx = w->x + w->w - 26;
    fill_rect(cx, w->y + 4, 20, 20, RGB(200, 60, 50));
    draw_text(cx + 6, w->y + 6, "X", RGB(255, 255, 255));
}
static void draw_terminal(struct window *w) {
    int tx = w->x + 10, ty = w->y + 36;
    int visible = (w->h - 36 - 26) / 16;
    int start = term_nlines > visible ? term_nlines - visible : 0;
    for (int i = 0; i < visible && start + i < term_nlines; i++)
        draw_text(tx, ty + i * 16, term_lines[start + i], th.win_text);
    /* input line */
    int iy = w->y + w->h - 24;
    fill_rect(w->x + 6, iy - 2, w->w - 12, 20, th.input_bg);
    char line[64];
    strcpy(line, "> "); strcat2(line, term_input);
    if ((timer_ticks / 50) % 2 == 0) strcat2(line, "_");
    draw_text(tx, iy, line, th.accent);
}
static void draw_sysinfo(struct window *w) {
    int tx = w->x + 12, ty = w->y + 40;
    char buf[80], n[24];
    draw_text(tx, ty, "NOVA OS - System Information", th.win_text); ty += 24;
    strcpy(buf, "Kernel: NOVA original (x86_64)"); draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Display: "); uitoa(fb.width, n); strcat2(buf, n); strcat2(buf, "x");
    uitoa(fb.height, n); strcat2(buf, n); draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Memory total: "); uitoa(pmm_total_kb() / 1024, n); strcat2(buf, n); strcat2(buf, " MB");
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Memory free : "); uitoa(pmm_free_kb() / 1024, n); strcat2(buf, n); strcat2(buf, " MB");
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Uptime: "); uitoa(uptime_seconds(), n); strcat2(buf, n); strcat2(buf, " s");
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Sched thread A: "); uitoa(counter_a, n); strcat2(buf, n);
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Sched thread B: "); uitoa(counter_b, n); strcat2(buf, n);
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    strcpy(buf, "Theme: "); strcat2(buf, theme_classic ? "Classic Mode" : "NOVA Modern");
    draw_text(tx, ty, buf, th.win_text); ty += 18;
    int files = 0; for (int i = 0; i < RAMFS_MAX_FILES; i++) if (ramfs_files[i].used) files++;
    strcpy(buf, "RAM files: "); uitoa(files, n); strcat2(buf, n);
    draw_text(tx, ty, buf, th.win_text);
}
static void draw_settings(struct window *w) {
    int tx = w->x + 12, ty = w->y + 40;
    draw_text(tx, ty, "Settings - Design Mode", th.win_text); ty += 26;
    draw_text(tx, ty, "Choose a design mode:", th.win_text); ty += 24;
    /* Modern button */
    fill_rect(w->x + 16, ty, 150, 36, theme_classic ? th.btn : th.accent);
    draw_rect_outline(w->x + 16, ty, 150, 36, th.win_border);
    draw_text(w->x + 30, ty + 10, "NOVA Modern", theme_classic ? th.btn_text : RGB(255, 255, 255));
    /* Classic button */
    fill_rect(w->x + 182, ty, 150, 36, theme_classic ? th.accent : th.btn);
    draw_rect_outline(w->x + 182, ty, 150, 36, th.win_border);
    draw_text(w->x + 196, ty + 10, "Classic Mode", theme_classic ? RGB(255, 255, 255) : th.btn_text);
    ty += 56;
    char buf[64];
    strcpy(buf, "Current: "); strcat2(buf, theme_classic ? "Classic Mode" : "NOVA Modern");
    draw_text(tx, ty, buf, th.win_text); ty += 22;
    draw_text(tx, ty, "Or type in terminal:", th.win_text); ty += 18;
    draw_text(tx, ty, "  mode classic / mode modern", th.win_text); ty += 22;
    draw_text(tx, ty, "Wallpaper: gradient (built-in)", th.win_text); ty += 18;
    draw_text(tx, ty, "Resolution: set by bootloader", th.win_text);
}
static void draw_window(struct window *w, int is_focused) {
    draw_window_frame(w, is_focused);
    if (w->type == WIN_TERM) draw_terminal(w);
    else if (w->type == WIN_INFO) draw_sysinfo(w);
    else draw_settings(w);
}
static void draw_start_menu(void) {
    int mw = 230, mh = 196, mx = 6, my = SH - 44 - mh;
    fill_rect(mx - 1, my - 1, mw + 2, mh + 2, th.win_border);
    fill_rect(mx, my, mw, mh, th.win_bg);
    const char *items[5] = { "Terminal", "System Info", "Settings", "Switch Design Mode", "About NOVA OS" };
    for (int i = 0; i < 5; i++) {
        int iy = my + 10 + i * 36;
        fill_rect(mx + 8, iy, mw - 16, 30, th.btn);
        draw_text(mx + 16, iy + 7, items[i], th.btn_text);
    }
}
static void draw_taskbar(void) {
    int ty = SH - 40;
    fill_rect(0, ty, SW, 40, th.taskbar);
    fill_rect(0, ty, SW, 2, th.accent);
    /* start button */
    fill_rect(8, ty + 6, 86, 28, th.start_btn);
    draw_text(22, ty + 12, "NOVA", RGB(255, 255, 255));
    /* window buttons */
    const char *names[3] = { "Terminal", "Sys Info", "Settings" };
    for (int i = 0; i < 3; i++) {
        if (!wins[i].open) continue;
        int bx = 110 + i * 110;
        fill_rect(bx, ty + 6, 100, 28, focused() == i ? th.accent : th.btn);
        draw_text(bx + 8, ty + 12, names[i], focused() == i ? RGB(255, 255, 255) : th.btn_text);
    }
    /* clock */
    int h, m, s; rtc_read(&h, &m, &s);
    char hh[3], mm[3], ss[3], clock[16];
    fmt2(hh, h); fmt2(mm, m); fmt2(ss, s);
    strcpy(clock, hh); strcat2(clock, ":"); strcat2(clock, mm); strcat2(clock, ":"); strcat2(clock, ss);
    draw_text(SW - 90, ty + 12, clock, th.taskbar_text);
}
static void draw_cursor(void) {
    int x = mouse_x, y = mouse_y;
    /* simple arrow: filled triangle-ish shape drawn row by row */
    static const char *shape[16] = {
        "X           ",
        "XX          ",
        "XWX         ",
        "XWWX        ",
        "XWWWX       ",
        "XWWWWX      ",
        "XWWWWWX     ",
        "XWWWWWWX    ",
        "XWWWWWX     ",
        "XWWXWX      ",
        "XWX XWX     ",
        "XX  XWX     ",
        "     XWX    ",
        "     XWX    ",
        "      XX    ",
    };
    for (int j = 0; j < 15; j++)
        for (int i = 0; shape[j][i]; i++) {
            if (shape[j][i] == 'X') putpixel(x + i, y + j, RGB(0, 0, 0));
            else if (shape[j][i] == 'W') putpixel(x + i, y + j, RGB(255, 255, 255));
        }
}
static void render(void) {
    draw_wallpaper();
    for (int i = 0; i < 3; i++) {
        struct window *w = &wins[zorder[i]];
        if (w->open) draw_window(w, focused() == zorder[i]);
    }
    if (start_open) draw_start_menu();
    draw_taskbar();
    draw_cursor();
    fb_flush();
}

/* ---------- interaction ---------- */
static int in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}
static void open_window(int type) {
    for (int i = 0; i < 3; i++) if (wins[i].type == type) {
        wins[i].open = 1; bring_front(i);
    }
    dirty = 1;
}
static void handle_click(int x, int y) {
    /* start menu items */
    if (start_open) {
        int mw = 230, mh = 196, mx = 6, my = SH - 44 - mh;
        if (in_rect(x, y, mx, my, mw, mh)) {
            for (int i = 0; i < 5; i++) {
                int iy = my + 10 + i * 36;
                if (in_rect(x, y, mx + 8, iy, mw - 16, 30)) {
                    start_open = 0;
                    if (i == 0) open_window(WIN_TERM);
                    else if (i == 1) open_window(WIN_INFO);
                    else if (i == 2) open_window(WIN_SETTINGS);
                    else if (i == 3) { theme_classic = !theme_classic; theme_apply(); }
                    else open_window(WIN_INFO);
                    dirty = 1;
                    return;
                }
            }
            return;
        }
        start_open = 0;
    }
    /* start button */
    if (in_rect(x, y, 8, SH - 34, 86, 28)) { start_open = !start_open; dirty = 1; return; }
    /* desktop icons */
    for (int i = 0; i < 3; i++) {
        int ix = 30, iy = 130 + i * 86;
        if (in_rect(x, y, ix, iy, 52, 40)) { open_window(i); return; }
    }
    /* windows, top first */
    for (int zi = 2; zi >= 0; zi--) {
        int wi = zorder[zi];
        struct window *w = &wins[wi];
        if (!w->open) continue;
        if (!in_rect(x, y, w->x, w->y, w->w, w->h)) continue;
        bring_front(wi);
        /* close button */
        if (in_rect(x, y, w->x + w->w - 26, w->y + 4, 20, 20)) {
            w->open = 0; dirty = 1; return;
        }
        /* settings buttons */
        if (w->type == WIN_SETTINGS) {
            int by = w->y + 40 + 26 + 24;
            if (in_rect(x, y, w->x + 16, by, 150, 36)) { theme_classic = 0; theme_apply(); dirty = 1; return; }
            if (in_rect(x, y, w->x + 182, by, 150, 36)) { theme_classic = 1; theme_apply(); dirty = 1; return; }
        }
        /* title bar drag */
        if (y < w->y + 28) { dragging = wi; drag_dx = x - w->x; drag_dy = y - w->y; }
        dirty = 1;
        return;
    }
    /* taskbar window buttons */
    for (int i = 0; i < 3; i++) {
        int bx = 110 + i * 110;
        if (wins[i].open && in_rect(x, y, bx, SH - 34, 100, 28)) { bring_front(i); dirty = 1; return; }
    }
}
static void handle_key(char c) {
    if (!wins[WIN_TERM].open || focused() != WIN_TERM) return;
    if (c == '\n') {
        term_input[term_len] = 0;
        char line[64];
        strcpy(line, "> "); strcat2(line, term_input);
        term_puts(line);
        term_command(term_input);
        term_len = 0; term_input[0] = 0;
    } else if (c == '\b') {
        if (term_len > 0) term_input[--term_len] = 0;
    } else if (c >= 32 && c < 127) {
        if (term_len < 54) { term_input[term_len++] = c; term_input[term_len] = 0; }
    }
    dirty = 1;
}

void gui_main(void) {
    SW = fb.width > MAXW ? MAXW : fb.width;
    SH = fb.height > MAXH ? MAXH : fb.height;
    theme_apply();
    wins[WIN_TERM] = (struct window){ 100, 150, 500, 350, 1, WIN_TERM, "Terminal" };
    wins[WIN_INFO] = (struct window){ 612, 60, 398, 290, 1, WIN_INFO, "System Info" };
    wins[WIN_SETTINGS] = (struct window){ 330, 260, 380, 250, 0, WIN_SETTINGS, "Settings" };
    zorder[0] = WIN_INFO; zorder[1] = WIN_SETTINGS; zorder[2] = WIN_TERM;
    term_puts("NOVA OS terminal. Type 'help'.");
    mouse_x = SW / 2; mouse_y = SH / 2;
    serial_print("[gui] desktop starting\n");
    uint64 last_render_tick = 0;
    for (;;) {
        int c;
        while ((c = kbd_getchar()) >= 0) handle_key((char)c);
        uint8 btns = mouse_buttons;
        if ((btns & 1) && !(prev_buttons & 1)) handle_click(mouse_x, mouse_y);
        if (!(btns & 1) && (prev_buttons & 1)) dragging = -1;
        if (dragging >= 0 && (btns & 1)) {
            struct window *w = &wins[dragging];
            w->x = mouse_x - drag_dx;
            w->y = mouse_y - drag_dy;
            if (w->x < 0) w->x = 0;
            if (w->y < 0) w->y = 0;
            if (w->x > SW - 80) w->x = SW - 80;
            if (w->y > SH - 80) w->y = SH - 80;
            dirty = 1;
        }
        prev_buttons = btns;
        if (mouse_moved) { mouse_moved = 0; dirty = 1; }
        if (dirty || timer_ticks - last_render_tick >= 50) {
            render();
            dirty = 0;
            last_render_tick = timer_ticks;
        }
        __asm__ volatile("hlt");
    }
}
