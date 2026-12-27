#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <stdio.h>

PSP_MODULE_INFO("NeonMemory", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define BUF 0x88000
#define RGB(r,g,b) (0xFF000000u|((b)<<16)|((g)<<8)|(r))
#define NS 24
#define NE 16
#define FLOOR 240
#define READY 3 /* bosses built so far, out of 10 */

static int running = 1;
static unsigned int *fb;
static int exit_cb(int a, int b, void *c) { running = 0; return 0; }
static int cb_thread(SceSize s, void *p) {
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static void rect(int x, int y, int w, int h, unsigned int c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < 272; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < 480; i++)
            fb[j * 512 + i] = c;
}
#include "text.h"
/* draw Arabic text centered on cx, top at y */
static void text(const Txt *t, int cx, int y, unsigned int c) {
    int x = cx - t->w / 2;
    for (int pass = 0; pass < 2; pass++) /* dark outline first, then smooth letters */
        for (int j = 0; j < t->h; j++)
            for (int i = 0; i < t->w; i++) {
                int a = t->bits[j * t->w + i], X = x + i, Y = y + j;
                if (!a) continue;
                if (!pass) {
                    if (a > 100) rect(X - 1, Y - 1, 3, 3, RGB(10, 5, 20));
                } else if (X >= 0 && X < 480 && Y >= 0 && Y < 272) {
                    unsigned int o = fb[Y * 512 + X], out = 0xFF000000u;
                    for (int k = 0; k < 24; k += 8)
                        out |= ((((c >> k) & 255) * a + ((o >> k) & 255) * (255 - a)) / 255) << k;
                    fb[Y * 512 + X] = out;
                }
            }
}
static void circle(int cx, int cy, int r, unsigned int c) {
    for (int y = -r; y <= r; y++) {
        int x = 0;
        while ((x + 1) * (x + 1) + y * y <= r * r) x++;
        rect(cx - x, cy + y, 2 * x + 1, 1, c);
    }
}
static int hit(float ax, float ay, int aw, int ah, float bx, float by, int bw, int bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

static int skin; /* hero colors follow the stage: {body, base, afterimage} */
static const unsigned int pal[3][3] = {
    {RGB(250, 250, 0), RGB(0, 55, 255), RGB(150, 140, 40)},
    {RGB(40, 215, 190), RGB(215, 110, 30), RGB(30, 120, 115)},
    {RGB(240, 240, 255), RGB(205, 30, 60), RGB(135, 135, 165)}};
static const char *bot[24] = {
"kkkkkkkkkkkkkkkkkkkk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyykkkkk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kyyyyyyyyyyyyyyyyyyk",
"kkkkkkkkkkkkkkkkkkkk",
"kbbkbbbbbkbbbbbkbbbk",
"kbbkbbbbbkbbbbbkbbbk",
"kbbkbbbbbkbbbbbkbbbk",
"kbbkbbbbbkbbbbbkbbbk",
"kkkkkkkkkkkkkkkkkkkk"};
/* draws the hero scaled to w x h, mirrored when facing left; tint 0 = normal colors */
static void hero(int x, int y, int w, int h, int face, int roll, unsigned int tint) {
    unsigned int hat = tint ? tint : RGB(5, 5, 5);
    rect(x + 4, y - 7, w - 8, 6, hat);  /* hat crown */
    rect(x - 2, y - 2, w + 4, 2, hat);  /* hat brim */
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int sx = i * 20 / w, sy = j * 24 / h;
            if (face < 0) sx = 19 - sx;
            char p = bot[sy][sx];
            if (roll && sy >= 19 && sy <= 22 && sx > 0 && sx < 19) p = bot[sy][1 + (sx + 2) % 18];
            unsigned int c = p == 'k' ? RGB(30, 30, 30) : p == 'y' ? pal[skin][0] : pal[skin][1];
            if (sx >= 16 && sx <= 17 && sy >= 4 && sy <= 6) c = RGB(40, 220, 255); /* blue eye */
            rect(x + i, y + j, 1, 1, tint ? tint : c);
        }
}

/* bosses: 0 old guard, 1 energy collector, 2 living generator */
static void boss_draw(int x, int y, int kind, int angry, int t) {
    unsigned int dk = RGB(25, 20, 35), eye = angry ? RGB(255, 40, 40) : RGB(255, 210, 50);
    if (kind == 0) {
        unsigned int c = angry ? RGB(150, 70, 60) : RGB(125, 115, 100);
        rect(x - 32, y - 16, 64, 50, dk); rect(x - 29, y - 13, 58, 44, c);
        rect(x - 21, y - 38, 42, 24, dk); rect(x - 18, y - 35, 36, 20, c);
        rect(x - 14, y - 30, 28, 8, dk); rect(x - 4 + (t / 20 % 3 - 1) * 7, y - 29, 9, 6, eye);
        for (int d = -1; d <= 1; d += 2) {
            circle(x + d * 40, y - 6, 14, dk); circle(x + d * 40, y - 6, 11, c);
            rect(x + d * 44 - 6, y + 6, 12, 28, c); rect(x + d * 44 - 9, y + 32, 18, 10, dk);
        }
        circle(x, y + 8, 10, dk); circle(x, y + 8, 6, eye);
        for (int k = 0; k < 6; k++) rect(x - 24 + k * 9, y - 8 + k % 2 * 28, 5, 3, RGB(120, 70, 35));
    } else if (kind == 1) {
        for (int d = -1; d <= 1; d += 2) {
            rect(x + d * 38 - 11, y - 28, 22, 52, dk); rect(x + d * 38 - 8, y - 25, 16, 46, RGB(90, 120, 100));
            int lv = (t / 4) % 40;
            rect(x + d * 38 - 5, y + 18 - lv, 10, lv, RGB(90, 255, 130));
        }
        circle(x, y, 34, dk); circle(x, y, 30, angry ? RGB(140, 60, 70) : RGB(110, 125, 135));
        circle(x, y + 8, 14, dk); circle(x, y + 8, 9 + (t / 6) % 4, RGB(90, 255, 130));
        rect(x - 18, y - 17, 12, 7, eye); rect(x + 6, y - 17, 12, 7, eye);
    } else {
        rect(x - 38, y - 22, 76, 56, dk); rect(x - 34, y - 18, 68, 48, angry ? RGB(120, 50, 70) : RGB(65, 70, 105));
        for (int k = -1; k <= 1; k++) {
            rect(x + k * 26 - 3, y - 46, 6, 26, RGB(180, 110, 60));
            for (int j = 0; j < 3; j++) rect(x + k * 26 - 8, y - 42 + j * 7, 16, 3, RGB(225, 150, 70));
            circle(x + k * 26, y - 48, 5, RGB(150, 230, 255));
        }
        rect(x - 24, y - 8, 14, 8, eye); rect(x + 10, y - 8, 14, 8, eye);
        for (int k = 0; k < 40; k++) rect(x - 20 + k, y + 14 + ((k + t / 3) / 4 % 2) * 6, 2, 3, RGB(150, 230, 255));
        if ((t / 8) % 2) for (int k = 0; k < 26; k++) rect(x - 26 + k, y - 48 + (k % 8), 3, 2, RGB(255, 255, 255));
    }
}
/* stage backdrops: echo city, metal forest, power station */
static void backdrop(int lv) {
    static const unsigned int sky[3] = {RGB(35, 45, 85), RGB(20, 60, 65), RGB(55, 30, 60)};
    unsigned int far = RGB(20, 22, 40);
    rect(0, 0, 480, FLOOR, sky[lv]);
    for (int k = 0; k < 7; k++) {
        int x = k * 74 + 8, h = 50 + (k * 47) % 70;
        if (lv == 0) {
            rect(x, FLOOR - h, 44, h, far);
            for (int j = 8; j < h - 8; j += 16) rect(x + 8 + (j + k) % 3 * 10, FLOOR - h + j, 6, 6, RGB(150, 140, 90));
        } else if (lv == 1) {
            rect(x + 18, FLOOR - h, 8, h, far);
            for (int j = 0; j < 3; j++) rect(x + 2 + j * 4, FLOOR - h + j * 18, 40 - j * 8, 6, RGB(60, 110, 110));
        } else {
            for (int j = 0; j < h; j++) { rect(x + j * 18 / h, FLOOR - h + h - 1 - j, 3, 1, far); rect(x + 40 - j * 18 / h, FLOOR - 1 - j, 3, 1, far); }
            rect(x, FLOOR - h, 44, 3, far); circle(x + 21, FLOOR - h, 4, RGB(150, 230, 255));
        }
    }
    rect(0, FLOOR, 480, 32, RGB(70, 65, 80)); rect(0, FLOOR, 480, 3, RGB(130, 125, 145));
}

static const int node[10][2] = {{40,205},{95,175},{150,205},{205,170},{262,198},
    {305,158},{248,128},{308,98},{372,128},{420,88}};

static void menu_draw(int sel, int beaten) {
    static int t;
    t++;
    for (int y = 0; y < 272; y += 8) /* evening sky */
        rect(0, y, 480, 8, RGB(20 + y / 3, 15 + y / 8, 60 + y / 6));
    for (int k = 0; k < 40; k++)
        if ((t / 16 + k) % 7) rect((k * 97) % 480, 45 + (k * 53) % 100, 2, 2, RGB(255, 255, 210));
    for (int x = 0; x < 480; x += 4) { /* mountains */
        int h = 40 + (x % 160 < 80 ? x % 160 : 160 - x % 160) / 2;
        rect(x, 236 - h, 4, h, RGB(45, 30, 70));
    }
    rect(0, 222, 480, 50, RGB(110, 80, 50));
    rect(408, 100, 30, 122, RGB(25, 18, 40)); /* storm tower */
    circle(423, 55, 16, RGB(60, 50, 95));
    circle(445, 58, 13, RGB(60, 50, 95));
    circle(403, 60, 12, RGB(60, 50, 95));
    if (t % 90 < 8) rect(421, 68, 4, 32, RGB(255, 245, 130));
    rect(8, 200, 26, 22, RGB(200, 160, 110)); /* village hut */
    for (int j = 0; j < 12; j++) rect(21 - j * 3 / 2, 188 + j, j * 3 + 1, 1, RGB(170, 60, 50));
    text(&tx_title[0], 240, 8, RGB(60, 240, 230));
    for (int i = 0; i < 9; i++) /* dotted road */
        for (int k = 1; k < 7; k++)
            rect(node[i][0] + (node[i+1][0] - node[i][0]) * k / 7,
                 node[i][1] + (node[i+1][1] - node[i][1]) * k / 7, 4, 4,
                 i < beaten ? RGB(255, 215, 60) : RGB(150, 140, 160));
    for (int i = 0; i < 10; i++) {
        int x = node[i][0], y = node[i][1];
        int open = i <= beaten && i < READY;
        if (i == sel) circle(x, y, 17 + (t / 10) % 3, RGB(255, 255, 255));
        circle(x, y, 15, RGB(25, 15, 30));
        circle(x, y, 12, i < beaten ? RGB(40, 170, 90) : open ? RGB(215, 60, 70) : RGB(90, 90, 105));
        if (!open) { /* small padlock */
            circle(x, y - 3, 5, RGB(200, 200, 210));
            circle(x, y - 3, 2, RGB(90, 90, 105));
            rect(x - 6, y - 2, 13, 9, RGB(220, 185, 60));
        }
    }
    skin = sel < READY ? sel : 0;
    hero(node[sel][0] - 10, node[sel][1] - 40 - (t / 15) % 2 * 2, 20, 24, 1, 0, 0);
    rect(60, 240, 360, 24, RGB(25, 15, 30));
    rect(60, 240, 360, 2, RGB(255, 215, 60));
}

/* story pictures */
static void bot_small(int x, int y, unsigned int c, unsigned int eye) {
    rect(x, y, 22, 20, c); rect(x + 4, y + 5, 5, 5, eye); rect(x + 13, y + 5, 5, 5, eye);
    rect(x + 3, y + 20, 5, 8, c); rect(x + 14, y + 20, 5, 8, c); rect(x + 10, y - 7, 2, 7, c);
}
static void screen(int x, int y, int w, int h) {
    rect(x - 4, y - 4, w + 8, h + 8, RGB(70, 75, 95));
    rect(x, y, w, h, RGB(10, 60, 75));
}
static void picture(int p, int t) {
    unsigned int metal = RGB(95, 100, 120), dk = RGB(30, 30, 45), cy = RGB(70, 230, 235), red = RGB(240, 50, 50);
    rect(90, 8, 300, 160, RGB(230, 230, 240));
    rect(94, 12, 292, 152, RGB(35, 40, 65));
    rect(94, 134, 292, 30, RGB(55, 55, 75));
    if (p == 1) { /* Neon at a big screen, face in shadow */
        screen(190, 30, 150, 80);
        for (int k = 0; k < 7; k++) rect(200, 40 + k * 10, 40 + (k * 37 + t / 6) % 90, 3, cy);
        hero(145, 92, 40, 48, 1, 0, 0);
        rect(147, 92, 36, 22, RGB(12, 12, 20));
    } else if (p == 2) { /* blueprint of project ZERO */
        screen(130, 24, 220, 100);
        for (int k = 0; k < 10; k++) rect(130 + k * 22, 24, 1, 100, RGB(30, 100, 115));
        circle(240, 88, 26, cy); circle(240, 88, 22, RGB(10, 60, 75)); circle(240, 88, 8, cy);
        rect(180, 86, 40, 4, cy); rect(260, 86, 40, 4, cy);
        text(&tx_zero[0], 240, 32, RGB(255, 255, 255));
    } else if (p == 3) { /* huge machine behind a closed door */
        rect(150, 24, 180, 116, metal); circle(240, 80, 40, dk); circle(240, 80, 14, red);
        for (int k = 0; k < 2; k++) rect(150 + k * 92, 24, 88, 116, RGB(80, 80, 95));
        rect(238, 24, 4, 116, (t / 10) % 2 ? red : dk);
        for (int j = 0; j < 34; j++) rect(240 - j / 2 - 2, 50 + j, j + 4, 1, RGB(250, 200, 30));
        rect(238, 60, 5, 14, dk); rect(238, 77, 5, 4, dk);
    } else if (p == 4) { /* repairing a small robot */
        rect(200, 112, 100, 6, metal); rect(210, 118, 6, 20, metal); rect(284, 118, 6, 20, metal);
        bot_small(238, 84, metal, (t / 15) % 2 ? cy : dk);
        hero(150, 92, 40, 48, 1, 0, 0);
        rect(190, 116, 44, 4, RGB(200, 200, 210));
        if ((t / 5) % 2) rect(236, 108, 7, 7, RGB(255, 240, 120));
    } else if (p == 5 || p == 6) { /* production line */
        rect(94, 120, 292, 14, dk);
        for (int k = 0; k < 12; k++) circle(104 + k * 26 + t / 3 % 26, 127, 4, metal);
        rect(94, 30, 60, 90, metal); rect(120, 66, 34, 54, dk);
        for (int k = 0; k < 3; k++) {
            int x = 165 + k * 72;
            bot_small(x, 90, p == 5 ? metal : RGB(70, 45, 55), p == 5 ? cy : red);
            if (p == 6) { rect(x - 12, 100, 14, 6, dk); rect(x + 20, 100, 14, 6, dk); }
        }
    } else if (p == 7 || p == 8) { /* the AI on the lab screen */
        screen(220, 28, 140, 92);
        if (p == 7) {
            circle(290, 72, 28, cy); circle(290, 72, 22, RGB(10, 60, 75));
            circle(290, 72, 8 + (t / 8) % 4, cy);
        } else for (int k = 0; k < 8; k++) {
            int x = 232 + k % 4 * 32, y = 40 + k / 4 * 40;
            bot_small(x, y + 8, (t / 12) % 8 >= k ? cy : metal, dk);
        }
        hero(140, 92, 40, 48, 1, 0, 0);
    } else if (p == 9) { /* building a giant combat robot */
        rect(200, 50, 90, 70, RGB(70, 45, 55)); rect(222, 24, 46, 28, RGB(70, 45, 55));
        rect(232, 34, 26, 7, red); rect(170, 58, 30, 50, metal); rect(290, 58, 30, 50, metal);
        rect(210, 120, 24, 20, metal); rect(256, 120, 24, 20, metal); circle(245, 82, 14, red);
        rect(110, 20, 6, 120, dk); rect(110, 20, 90, 6, dk);
        if ((t / 6) % 2) circle(202, 52, 6, RGB(255, 240, 120));
        hero(125, 104, 30, 36, 1, 0, 0);
    }
}
static void story_draw(const Page *p, int t) {
    rect(0, 0, 480, 272, RGB(5, 5, 14));
    if (p->pic) picture(p->pic, t);
    int step = p->pic ? 22 : 30, y = p->pic ? 174 : 126 - p->n * 15;
    for (int i = 0; i < p->n && t >= i * 25; i++) { /* lines appear one by one */
        const Txt *l = &tx_line[p->first + i];
        text(l, 240, y + i * step, RGB(255, 255, 255));
    }
    text(&tx_msg[3], p->pic ? 440 : 240, p->pic ? 146 : 248, RGB(255, 215, 60));
}

static void menu_text(int sel, int beaten) {
    for (int i = 0; i < READY && i <= beaten; i++)
        text(&tx_num[i], node[i][0], node[i][1] - 5, RGB(255, 255, 255));
    const Txt *t = sel >= READY ? &tx_soon[sel] : sel > beaten ? &tx_lock[sel - 1] : &tx_sel[sel];
    text(t, 240, 244, RGB(255, 255, 255));
}

/* snail-shell crystal blaster */
static void gem(int x, int y, int r, unsigned int c) {
    for (int j = -r; j <= r; j++) {
        int w = r - (j < 0 ? -j : j);
        rect(x - w, y + j, 2 * w + 1, 1, c);
    }
}
static void weapon(int px, int py, int face, int up, int t) {
    int dx = up ? 0 : face, dy = up ? -1 : 0;
    int x = up ? px + 9 : px + 9 + face * 12, y = up ? py - 10 : py + 14;
    circle(x, y, 7, RGB(20, 10, 30));
    circle(x, y, 6, RGB(170, 70, 220));
    circle(x + 1, y, 4, RGB(60, 230, 220));
    circle(x, y + 1, 2, RGB(170, 70, 220));
    for (int k = 0; k < 10; k++) {
        int half = 2 + k / 2;
        unsigned int c = (k / 3) % 2 ? RGB(60, 230, 220) : RGB(255, 90, 180);
        if (up) rect(x - half, y - 6 - k, half * 2, 1, c);
        else rect(x + dx * (6 + k), y - half, 1, half * 2, c);
    }
    gem(x + dx * 22, y + dy * 22, 3 + (t / 4) % 3, RGB(255, 250, 150));
    gem(x + dx * 22, y + dy * 22, 2, RGB(255, 255, 255));
}
/* boss attacks: dark rim + bright core */
static void danger(int x, int y, int roll, int kind, int dir, int t) {
    static const unsigned int col[3][2] = {
        {RGB(60, 200, 255), RGB(210, 250, 255)},
        {RGB(255, 165, 30), RGB(255, 240, 150)},
        {RGB(255, 50, 210), RGB(255, 200, 250)}};
    static const int ring[8][2] = {{10,0},{7,7},{0,10},{-7,7},{-10,0},{-7,-7},{0,-10},{7,-7}};
    unsigned int c = col[kind][0], core = col[kind][1], rim = RGB(10, 5, 15);
    if (!roll) {
        for (int j = 0; j < 9; j++) rect(x - j / 2 - 1, y - 12 + j, j + 2, 1, rim);
        circle(x, y, 8, rim);
        for (int j = 0; j < 9; j++) rect(x - j / 3, y - 10 + j, 2 * (j / 3) + 1, 1, c);
        circle(x, y, 6, c);
        circle(x - 1, y - 1, 3, core);
    } else {
        for (int k = 3; k >= 1; k--) circle(x - dir * k * 10, y + (t / 3 + k) % 3 - 1, 9 - k * 2, c);
        for (int k = 0; k < 8; k += 2) {
            int a = (k + (t / 3) * (dir > 0 ? 1 : 7)) % 8;
            circle(x + ring[a][0] * 13 / 10, y + ring[a][1] * 13 / 10, 3, core);
        }
        circle(x, y, 12, rim);
        circle(x, y, 10, RGB(235, 45, 30));
        circle(x, y, 7, c);
        circle(x, y, 3, core);
    }
}

typedef struct { float x, y, vx, vy; int on, roll; } Obj;

int main(void) {
    int th = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    Obj shot[NS], foe[NE];
    float px, py, vy, bx, by, bdir;
    int hp, boss, face, cool, safe, t, back = 1, reset = 1, level = 0, intro = 0, old = 0, dash = 0, dcool = 0, walk = 0;
    int menu = 1, sel = 0, beaten = 0, memory = 0, mt = 0, page = 0, zx = -100;
    FILE *sv = fopen("save.dat", "rb");
    if (sv) {
        beaten = fgetc(sv);
        if (beaten < 0 || beaten > READY) beaten = 0;
        fclose(sv);
    }
    SceCtrlData pad;

    while (running) {
        sceCtrlReadBufferPositive(&pad, 1);
        if (reset) {
            px = 60; py = FLOOR - 24; vy = 0; bx = 360; by = 78; bdir = -1;
            hp = level == 0 ? 5 : 4; boss = 100; face = 1; cool = safe = t = dash = dcool = 0; zx = -100;
            for (int i = 0; i < NS; i++) shot[i].on = 0;
            for (int i = 0; i < NE; i++) foe[i].on = 0;
            reset = 0;
        }
        int angry = boss <= 50;
        int press = pad.Buttons & ~old;
        old = pad.Buttons;


        if (menu) {
            if ((press & (PSP_CTRL_RIGHT | PSP_CTRL_UP)) && sel < 9) sel++;
            if ((press & (PSP_CTRL_LEFT | PSP_CTRL_DOWN)) && sel > 0) sel--;
            if ((press & PSP_CTRL_CROSS) && sel < READY && sel <= beaten) {
                level = sel; menu = 0; intro = 1; reset = 1; page = 0; mt = 0;
            }
        } else if (memory) {
            if (press & PSP_CTRL_CROSS) { mt = 0; if (++page == mem_n[level]) { memory = 0; menu = 1; } }
        } else if (intro) {
            if (press & PSP_CTRL_CROSS) { mt = 0; if (++page == in_n[level]) { intro = 0; reset = 1; } }
        } else if (hp > 0 && boss > 0) {
            t++;
            /* player */
            int left = (pad.Buttons & PSP_CTRL_LEFT) || pad.Lx < 60;
            int right = (pad.Buttons & PSP_CTRL_RIGHT) || pad.Lx > 196;
            if (dcool) dcool--;
            if ((press & PSP_CTRL_CIRCLE) && !dcool) { dash = 12; dcool = 40; }
            if (left || right) walk++; else walk = 0;
            if (left) { px -= 3; face = -1; }
            if (right) { px += 3; face = 1; }
            if (px < 0) px = 0;
            if (px > 462) px = 462;
            if ((pad.Buttons & PSP_CTRL_CROSS) && py >= FLOOR - 24) vy = -9;
            if (dash) { dash--; px += face * 8; vy = 0; }
            else { vy += 0.45f; py += vy; }
            if (px < 0) px = 0;
            if (px > 462) px = 462;
            if (py > FLOOR - 24) { py = FLOOR - 24; vy = 0; }
            if (cool) cool--;
            if (safe) safe--;
            if ((pad.Buttons & PSP_CTRL_SQUARE) && !cool) {
                int up = pad.Buttons & PSP_CTRL_UP;
                for (int i = 0; i < NS; i++) if (!shot[i].on) {
                    shot[i] = (Obj){px + 7, py + 8, up ? 0 : 7.0f * face, up ? -7.0f : 0, 1, 0};
                    cool = 9;
                    break;
                }
            }
            /* each boss moves and attacks in its own way */
            {
                int k = level % 3;
                Obj add[2]; int n = 0;
                if (k == 0) { /* old guard: walks to you, shakes, charges, stomps */
                    int c = t % 240;
                    by = 198;
                    if (c < 120) { bdir = px > bx ? 1 : -1; bx += bdir * (angry ? 1.4f : 0.9f); }
                    else if (c < 160) bx += (t / 3 % 2) ? 3 : -3; /* warning shake */
                    else if (c < 195) bx += bdir * (angry ? 5.5f : 4.5f);
                    else if (c == 215) {
                        add[n++] = (Obj){bx - 30, FLOOR - 20, -3.5f, 0, 1, 1};
                        add[n++] = (Obj){bx + 10, FLOOR - 20, 3.5f, 0, 1, 1};
                    }
                    if (bx < 40) bx = 40;
                    if (bx > 440) bx = 440;
                    if (!safe && !dash && hit(px + 2, py + 2, 14, 20, bx - 30, by - 20, 60, 62)) { hp--; safe = level == 0 ? 85 : level == 1 ? 75 : 65; }
                } else if (k == 1) { /* energy collector: figure eight, aimed orbs */
                    float u = (t % 360) / 360.0f, v = (t % 180) / 180.0f;
                    bx = 240 + 170 * (u < 0.5f ? 4 * u - 1 : 3 - 4 * u);
                    by = 85 + 35 * (v < 0.5f ? 4 * v - 1 : 3 - 4 * v);
                    if (t % (angry ? 55 : 80) == 0)
                        add[n++] = (Obj){bx, by + 20, (px - bx) / 72, (py - by) / 72, 1, 0};
                } else { /* living generator: teleports and calls lightning */
                    static const int sx[3] = {90, 390, 240}, sy[3] = {90, 100, 65};
                    int every = angry ? 100 : 150;
                    bx = sx[t / every % 3]; by = sy[t / every % 3];
                    if (t % 90 == 0) zx = px + 9;
                    if (t % 90 >= 45 && t % 90 < 62 && !safe && !dash && px + 16 > zx - 14 && px + 2 < zx + 14) { hp--; safe = level == 0 ? 85 : level == 1 ? 75 : 65; }
                    if (t % (angry ? 80 : 130) == 40) {
                        int l = px > 240;
                        add[n++] = (Obj){l ? -20 : 480, FLOOR - 20, l ? 4.0f : -4.0f, 0, 1, 1};
                    }
                }
                for (int i = 0; i < NE && n; i++) if (!foe[i].on) foe[i] = add[--n];
            }
            for (int i = 0; i < NS; i++) if (shot[i].on) {
                Obj *s = &shot[i];
                s->x += s->vx; s->y += s->vy;
                if (s->x < 0 || s->x > 480 || s->y < 0) s->on = 0;
                else if (hit(s->x, s->y, 6, 6, bx - 50, by - 35, 100, 65)) { s->on = 0; boss -= level == 0 ? 3 : 2; }
            }
            for (int i = 0; i < NE; i++) if (foe[i].on) {
                Obj *f = &foe[i];
                f->x += f->vx; f->y += f->vy;
                int w = f->roll ? 20 : 10;
                if (f->x < -30 || f->x > 500 || f->y > FLOOR) f->on = 0;
                else if (!safe && !dash && hit(px + 2, py + 2, 14, 20, f->x, f->y, w, w)) { hp--; safe = level == 0 ? 85 : level == 1 ? 75 : 65; f->on = 0; }
            }
        } else if (boss <= 0 && (press & PSP_CTRL_START)) {
            memory = 1; page = 0; mt = 0;
        } else if (press & PSP_CTRL_START) {
            reset = 1;
        } else if (press & PSP_CTRL_SELECT) menu = 1;

        /* a win unlocks the next boss and is saved */
        if (!menu && !intro && boss <= 0 && level == beaten) {
            beaten++;
            if (beaten < READY) sel = beaten;
            FILE *out = fopen("save.dat", "wb");
            if (out) { fputc(beaten, out); fclose(out); }
        }

        /* draw */
        fb = (unsigned int *)(0x44000000 + back * BUF);
        backdrop(level % 3);
        if (boss > 0) boss_draw(bx, by, level % 3, angry, t);
        if (level % 3 == 2 && boss > 0 && zx > 0) { /* lightning: warning, then strike */
            int c = t % 90;
            if (c < 45 && t / 4 % 2) rect(zx - 14, FLOOR - 4, 28, 4, RGB(255, 60, 60));
            if (c >= 45 && c < 62)
                for (int y = 0; y < FLOOR; y += 12) {
                    rect(zx - 8 + (y / 12 % 2) * 8, y, 10, 13, RGB(150, 230, 255));
                    rect(zx - 5 + (y / 12 % 2) * 8, y, 4, 13, RGB(255, 255, 255));
                }
        }
        skin = level % 3;
        if (safe % 10 < 5) {
            /* afterimages and speed lines while dashing */
            if (dash) for (int k = 3; k >= 1; k--) {
                hero(px - 1 - face * k * 17, py, 20, 24, face, 0, pal[skin][2]);
                rect(px - face * k * 22 + 2, py - 4 + k * 8, 16, 2, RGB(255, 255, 255));
            }
            int bob = walk && !dash && py >= FLOOR - 24 ? (walk / 5) % 2 : 0;
            if (dash) hero(px - 5, py + 6, 28, 18, face, 0, 0);
            else hero(px - 1, py - bob, 20, 24, face, (walk / 3) % 2, 0);
        }
        if (((pad.Buttons & PSP_CTRL_SQUARE) || cool) && !dash)
            weapon(px, py, face, (pad.Buttons & PSP_CTRL_UP) != 0, t);
        for (int i = 0; i < NS; i++) if (shot[i].on) { /* spinning crystals with a tail */
            int x = shot[i].x + 3, y = shot[i].y + 3;
            int sx = shot[i].vx > 0 ? 1 : shot[i].vx < 0 ? -1 : 0, sy = shot[i].vy < 0 ? -1 : 0;
            gem(x - sx * 12, y - sy * 12, 2, RGB(170, 70, 220));
            gem(x - sx * 7, y - sy * 7, 3, RGB(255, 90, 180));
            gem(x, y, (t / 3) % 2 ? 6 : 4, RGB(60, 230, 220));
            gem(x, y, 2, RGB(255, 255, 255));
        }
        for (int i = 0; i < NE; i++) if (foe[i].on) {
            int o = foe[i].roll ? 10 : 5;
            danger(foe[i].x + o, foe[i].y + o, foe[i].roll, level % 3, foe[i].vx > 0 ? 1 : -1, t);
        }
        rect(140, 8, 200, 8, RGB(30, 30, 30));
        if (boss > 0) rect(140, 8, boss * 2, 8, RGB(220, 50, 60));
        for (int i = 0; i < hp; i++) circle(14 + i * 18, 258, 7, RGB(240, 60, 90));

        if (menu) menu_draw(sel, beaten);
        else if (memory && page < mem_n[level]) story_draw(&pages[mem_at[level] + page], mt++);
        else if (intro && page < in_n[level]) story_draw(&pages[in_at[level] + page], mt++);
        unsigned int white = RGB(255, 255, 255);
        if (menu) menu_text(sel, beaten);
        else if (memory || intro) {
        } else if (hp <= 0 || boss <= 0) {
            text(&tx_msg[boss <= 0 ? 0 : 1], 240, 118, white);
            text(&tx_msg[2], 240, 142, RGB(255, 215, 60));
        }
        sceDisplayWaitVblankStart();
        sceDisplaySetFrameBuf((void *)(0x44000000 + back * BUF), 512,
                              PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
        back ^= 1;
    }
    sceKernelExitGame();
    return 0;
}
