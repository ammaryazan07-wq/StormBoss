#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>

PSP_MODULE_INFO("StormBoss", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define BUF 0x88000
#define RGB(r,g,b) (0xFF000000u|((b)<<16)|((g)<<8)|(r))
#define NS 24
#define NE 16
#define FLOOR 240

static int running = 1;
static const char *story[4][3] = {
  {"Storm clouds stole the sun from Sand Village.", "Bolt, a little repair robot, goes to get it back.", "Boss 1: GRUMBLE, the gate keeper."},
  {"Grumble drops a golden key and flees.", "The key opens the road to the Dusty Peaks.", "Boss 2: DUSTER, the sandstorm cloud."},
  {"Duster confesses: the Queen holds the sun.", "Bolt climbs the last tower alone.", "Boss 3: QUEEN THUNDERA."},
  {"The sun is free and the village shines again.", "Bolt goes home a hero.", "THE END"}};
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

typedef struct { float x, y, vx, vy; int on, roll; } Obj;

int main(void) {
    int th = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    Obj shot[NS], foe[NE];
    float px, py, vy, bx, by, bdir;
    int hp, boss, face, cool, safe, t, back = 1, reset = 1, level = 0, intro = 1, old = 0;
    SceCtrlData pad;

    while (running) {
        sceCtrlReadBufferPositive(&pad, 1);
        if (reset) {
            px = 60; py = FLOOR - 24; vy = 0; bx = 360; by = 70; bdir = -1;
            hp = 3; boss = 100; face = 1; cool = safe = t = 0;
            for (int i = 0; i < NS; i++) shot[i].on = 0;
            for (int i = 0; i < NE; i++) foe[i].on = 0;
            reset = 0;
        }
        int angry = boss <= 50;
        int press = pad.Buttons & ~old;
        old = pad.Buttons;


        if (intro) {
            if (press & PSP_CTRL_CROSS) {
                intro = 0;
                if (level == 3) { level = 0; intro = 1; }
                reset = 1;
            }
        } else if (hp > 0 && boss > 0) {
            t++;
            /* player */
            int left = (pad.Buttons & PSP_CTRL_LEFT) || pad.Lx < 60;
            int right = (pad.Buttons & PSP_CTRL_RIGHT) || pad.Lx > 196;
            if (left) { px -= 3; face = -1; }
            if (right) { px += 3; face = 1; }
            if (px < 0) px = 0;
            if (px > 462) px = 462;
            if ((pad.Buttons & PSP_CTRL_CROSS) && py >= FLOOR - 24) vy = -9;
            vy += 0.45f; py += vy;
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
            /* boss */
            bx += bdir * ((angry ? 2.2f : 1.2f) + level * 0.5f);
            if (bx < 80) bdir = 1;
            if (bx > 400) bdir = -1;
            /* attack 1: rain, attack 2: rolling ball */
            int rain = t % ((angry ? 30 : 48) - level * 6) == 0;
            int ball = t % ((angry ? 100 : 150) - level * 20) == 0;
            for (int i = 0; i < NE && (rain || ball); i++) if (!foe[i].on) {
                if (rain) { foe[i] = (Obj){bx, by + 25, (px - bx) / 70, 2.5f, 1, 0}; rain = 0; }
                else {
                    int l = px > 240;
                    foe[i] = (Obj){l ? -20 : 480, FLOOR - 20, l ? 3.5f : -3.5f, 0, 1, 1};
                    ball = 0;
                }
            }
            for (int i = 0; i < NS; i++) if (shot[i].on) {
                Obj *s = &shot[i];
                s->x += s->vx; s->y += s->vy;
                if (s->x < 0 || s->x > 480 || s->y < 0) s->on = 0;
                else if (hit(s->x, s->y, 6, 6, bx - 40, by - 25, 80, 50)) { s->on = 0; boss -= 2; }
            }
            for (int i = 0; i < NE; i++) if (foe[i].on) {
                Obj *f = &foe[i];
                f->x += f->vx; f->y += f->vy;
                int w = f->roll ? 20 : 10;
                if (f->x < -30 || f->x > 500 || f->y > FLOOR) f->on = 0;
                else if (!safe && hit(px + 2, py + 2, 14, 20, f->x, f->y, w, w)) { hp--; safe = 70; f->on = 0; }
            }
        } else if (press & PSP_CTRL_START) {
            if (boss <= 0) { level++; intro = 1; }
            reset = 1;
        }

        /* draw */
        fb = (unsigned int *)(0x44000000 + back * BUF);
        rect(0, 0, 480, FLOOR, RGB(40, 60, 110));
        rect(0, FLOOR, 480, 32, RGB(90, 60, 40));
        unsigned int col[3] = {RGB(130, 100, 180), RGB(190, 150, 80), RGB(70, 70, 120)};
        unsigned int bc = angry ? RGB(170, 50, 90) : col[level % 3];
        if (boss > 0) {
            circle(bx - 25, by + 5, 20, bc);
            circle(bx, by - 8, 28, bc);
            circle(bx + 27, by + 5, 20, bc);
            circle(bx - 10, by - 6, 5, RGB(255, 230, 60));
            circle(bx + 12, by - 6, 5, RGB(255, 230, 60));
            rect(bx - 12, by + 9, 26, angry ? 8 : 4, RGB(20, 10, 30));
        }
        if (safe % 10 < 5) {
            rect(px, py, 18, 20, RGB(60, 210, 130));
            rect(px + (face > 0 ? 10 : 3), py + 4, 5, 5, RGB(255, 255, 255));
            rect(px + 2, py + 20, 5, 4, RGB(30, 30, 30));
            rect(px + 11, py + 20, 5, 4, RGB(30, 30, 30));
            rect(px + 8, py - 6, 2, 6, RGB(255, 140, 0));
        }
        for (int i = 0; i < NS; i++) if (shot[i].on) rect(shot[i].x, shot[i].y, 6, 6, RGB(255, 240, 100));
        for (int i = 0; i < NE; i++) if (foe[i].on) {
            if (foe[i].roll) circle(foe[i].x + 10, foe[i].y + 10, 10, RGB(230, 90, 50));
            else circle(foe[i].x + 5, foe[i].y + 5, 5, RGB(120, 200, 255));
        }
        rect(140, 8, 200, 8, RGB(30, 30, 30));
        if (boss > 0) rect(140, 8, boss * 2, 8, RGB(220, 50, 60));
        for (int i = 0; i < hp; i++) circle(14 + i * 18, 258, 7, RGB(240, 60, 90));

        pspDebugScreenSetOffset(back * BUF);
        pspDebugScreenEnableBackColor(0);
        if (intro) {
            rect(0, 0, 480, 272, RGB(15, 15, 40));
            for (int i = 0; i < 3; i++) {
                pspDebugScreenSetXY(8, 10 + i * 3);
                pspDebugScreenPrintf("%s", story[level][i]);
            }
            pspDebugScreenSetXY(26, 24);
            pspDebugScreenPrintf("PRESS X");
        } else if (hp <= 0 || boss <= 0) {
            pspDebugScreenSetXY(24, 15);
            pspDebugScreenPrintf(boss <= 0 ? "YOU WIN!" : "GAME OVER");
            pspDebugScreenSetXY(21, 17);
            pspDebugScreenPrintf("PRESS START");
        }
        sceDisplayWaitVblankStart();
        sceDisplaySetFrameBuf((void *)(0x44000000 + back * BUF), 512,
                              PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
        back ^= 1;
    }
    sceKernelExitGame();
    return 0;
}
