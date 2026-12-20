#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#include <orbis/Pad.h>
#include "gfx.h"
#include "pkg.h"
#include "scanner.h"

/* Кнопки DualShock 4 (маска в OrbisPadData.buttons) */
#define PAD_OPTIONS  0x0008
#define PAD_UP       0x0010
#define PAD_DOWN     0x0040
#define PAD_L1       0x0400
#define PAD_R1       0x0800
#define PAD_TRIANGLE 0x1000
#define PAD_CIRCLE   0x2000
#define PAD_CROSS    0x4000
#define PAD_SQUARE   0x8000

/* Цвета 0xAARRGGBB, тёмная тема */
#define C_BG     0xFF0E1118u
#define C_PANEL  0xFF171C26u
#define C_SEL    0xFF2A6CF0u
#define C_TEXT   0xFFE8ECF4u
#define C_DIM    0xFF8A93A6u
#define C_OK     0xFF3DD68Cu
#define C_MARK   0xFFFFC857u

#define ROWS     16
#define ROW_H    48
#define LIST_X   40
#define LIST_Y   170
#define LIST_W   1100

static PkgInfo g_items[SCAN_MAX];
static int     g_count;
static int     g_view[SCAN_MAX];   /* индексы g_items, прошедшие фильтр */
static int     g_view_n;
static char    g_marked[SCAN_MAX]; /* Квадрат: пакетный выбор */
static int     g_tab;              /* 0 = все, 1 = USB, 2 = HDD */
static int     g_sel, g_top;
static char    g_status[96] = "READY";

static const char *TAB_NAMES[] = { "ALL", "USB", "HDD" };

static void rebuild_view(void)
{
    g_view_n = 0;
    for (int i = 0; i < g_count; i++)
        if (g_tab == 0 || g_items[i].source == g_tab - 1) g_view[g_view_n++] = i;
    if (g_sel >= g_view_n) g_sel = g_view_n ? g_view_n - 1 : 0;
    if (g_top > g_sel) g_top = g_sel;
}

static void rescan(void)
{
    memset(g_marked, 0, sizeof g_marked);
    g_count = scan_all(g_items, SCAN_MAX);
    rebuild_view();
    snprintf(g_status, sizeof g_status, "FOUND %d PKG", g_count);
}

static void fmt_size(uint64_t b, char *out, size_t cap)
{
    if (b >= (1ull << 30))      snprintf(out, cap, "%.2f GB", (double)b / (1ull << 30));
    else if (b >= (1ull << 20)) snprintf(out, cap, "%.1f MB", (double)b / (1ull << 20));
    else                        snprintf(out, cap, "%llu KB", (unsigned long long)(b >> 10));
}

static void draw_ui(void)
{
    char buf[160], sz[32];
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_BG);

    /* шапка + вкладки */
    gfx_text(40, 36, 5, C_TEXT, "EASYPSINSTALL");
    for (int t = 0; t < 3; t++) {
        int x = 40 + t * 150;
        gfx_rect(x, 108, 130, 40, t == g_tab ? C_SEL : C_PANEL);
        gfx_text(x + 20, 120, 3, C_TEXT, TAB_NAMES[t]);
    }
    gfx_text(500, 118, 3, C_DIM, "L1 / R1 - FILTER");

    /* список */
    gfx_rect(LIST_X - 10, LIST_Y - 10, LIST_W + 20, ROWS * ROW_H + 20, C_PANEL);
    if (g_view_n == 0)
        gfx_text(LIST_X + 10, LIST_Y + 20, 3, C_DIM, "NO PKG FOUND. USE /DATA/PKG OR USB. OPTIONS = RESCAN");
    for (int r = 0; r < ROWS && g_top + r < g_view_n; r++) {
        int idx = g_view[g_top + r];
        const PkgInfo *p = &g_items[idx];
        int y = LIST_Y + r * ROW_H;
        if (g_top + r == g_sel) gfx_rect(LIST_X, y, LIST_W, ROW_H - 4, C_SEL);
        if (g_marked[idx]) gfx_rect(LIST_X + 6, y + 10, 20, 20, C_MARK);

        char title[48];
        snprintf(title, sizeof title, "%.44s", p->title);
        gfx_text(LIST_X + 40, y + 10, 3, C_TEXT, title);
        gfx_text(LIST_X + 640, y + 10, 3, C_DIM, pkg_kind_name(p->kind));
        fmt_size(p->size, sz, sizeof sz);
        gfx_text(LIST_X + 820, y + 10, 3, C_DIM, sz);
        gfx_text(LIST_X + 1030, y + 10, 3, C_DIM, p->source == 0 ? "USB" : "HDD");
    }

    /* панель деталей */
    int px = 1200;
    gfx_rect(px, LIST_Y - 10, 680, ROWS * ROW_H + 20, C_PANEL);
    if (g_view_n > 0) {
        const PkgInfo *p = &g_items[g_view[g_sel]];
        gfx_rect(px + 30, LIST_Y + 20, 256, 256, C_BG);          /* место под icon0.png (шаг 2) */
        gfx_text(px + 140, LIST_Y + 130, 6, C_DIM, p->kind == PKG_GAME ? "G" : p->kind == PKG_PATCH ? "P" : p->kind == PKG_DLC ? "D" : "A");
        snprintf(buf, sizeof buf, "%.28s", p->title);
        gfx_text(px + 310, LIST_Y + 30, 3, C_TEXT, buf);
        snprintf(buf, sizeof buf, "TITLE ID: %s", p->title_id);   gfx_text(px + 310, LIST_Y + 80,  2, C_DIM, buf);
        snprintf(buf, sizeof buf, "TYPE: %s", pkg_kind_name(p->kind)); gfx_text(px + 310, LIST_Y + 110, 2, C_DIM, buf);
        snprintf(buf, sizeof buf, "VERSION: %s", p->version);     gfx_text(px + 310, LIST_Y + 140, 2, C_DIM, buf);
        fmt_size(p->size, sz, sizeof sz);
        snprintf(buf, sizeof buf, "SIZE: %s", sz);                gfx_text(px + 310, LIST_Y + 170, 2, C_DIM, buf);
        snprintf(buf, sizeof buf, "%.50s", p->content_id);        gfx_text(px + 30,  LIST_Y + 300, 2, C_DIM, buf);
        const char *slash = strrchr(p->path, '/');
        snprintf(buf, sizeof buf, "%.50s", slash ? slash + 1 : p->path); gfx_text(px + 30, LIST_Y + 330, 2, C_DIM, buf);
    }

    /* подвал */
    int marked = 0;
    for (int i = 0; i < g_count; i++) marked += g_marked[i];
    snprintf(buf, sizeof buf, "SELECTED: %d", marked);
    gfx_text(40, 1000, 3, C_MARK, buf);
    gfx_text(300, 1000, 3, C_OK, g_status);
    gfx_text(40, 1040, 2, C_DIM, "X INSTALL   SQUARE SELECT   TRIANGLE OPTIONS   CIRCLE EXIT   OPTIONS RESCAN");
}

int main(void)
{
    sceUserServiceInitialize(NULL);
    int userId = 0;
    sceUserServiceGetInitialUser(&userId);

    scePadInit();
    int pad = scePadOpen(userId, 0, 0, NULL);

    if (gfx_init() != 0) return 1;
    rescan();

    unsigned prev = 0;
    int hold = 0;
    for (;;) {
        OrbisPadData d;
        memset(&d, 0, sizeof d);
        if (pad >= 0) scePadReadState(pad, &d);
        unsigned now = d.buttons;
        unsigned pressed = now & ~prev;   /* фронт: кнопка нажата именно в этом кадре */
        prev = now;

        /* крестовина: автоповтор при удержании */
        int step = 0;
        if (pressed & (PAD_UP | PAD_DOWN)) { hold = 0; step = (pressed & PAD_DOWN) ? 1 : -1; }
        else if (now & (PAD_UP | PAD_DOWN)) { if (++hold > 20 && hold % 3 == 0) step = (now & PAD_DOWN) ? 1 : -1; }
        else hold = 0;
        if (step && g_view_n) {
            g_sel += step;
            if (g_sel < 0) g_sel = 0;
            if (g_sel >= g_view_n) g_sel = g_view_n - 1;
            if (g_sel < g_top) g_top = g_sel;
            if (g_sel >= g_top + ROWS) g_top = g_sel - ROWS + 1;
        }

        if (pressed & PAD_R1) { g_tab = (g_tab + 1) % 3; g_sel = g_top = 0; rebuild_view(); }
        if (pressed & PAD_L1) { g_tab = (g_tab + 2) % 3; g_sel = g_top = 0; rebuild_view(); }
        if ((pressed & PAD_SQUARE) && g_view_n) g_marked[g_view[g_sel]] ^= 1;
        if (pressed & PAD_OPTIONS) rescan();
        if ((pressed & PAD_CROSS) && g_view_n)
            snprintf(g_status, sizeof g_status, "INSTALL NOT IMPLEMENTED YET (STEP 2)");
        if ((pressed & PAD_TRIANGLE) && g_view_n)
            snprintf(g_status, sizeof g_status, "OPTIONS MENU NOT IMPLEMENTED YET (STEP 3)");
        if (pressed & PAD_CIRCLE) break;

        draw_ui();
        gfx_flip();
    }
    return 0;
}
