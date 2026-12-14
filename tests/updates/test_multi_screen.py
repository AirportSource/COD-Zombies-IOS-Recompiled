"""Check the game window on one and several screens, and the background frame cap.
Usage: python test_multi_screen.py
"""
import os
import subprocess
import tempfile
from pathlib import Path

windows = Path(__file__).resolve().parents[2]/'src/windows'

stubs = r'''
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <stdint.h>
typedef unsigned u32;
static int preview = 1, screens, moves;
static RECT screen[9], window;
static LONG overlap(const RECT *a, const RECT *b){
    LONG x = min(a->right, b->right)-max(a->left, b->left), y = min(a->bottom, b->bottom)-max(a->top, b->top);
    return x > 0 && y > 0 ? x*y : 0;
}
static HMONITOR from_rect(const RECT *r, DWORD flags){
    int best = -1; LONG area = 0;
    for(int i=0; i<screens; i++) if(overlap(r, screen+i) > area){ area = overlap(r, screen+i); best = i; }
    if(best < 0 && flags == MONITOR_DEFAULTTONEAREST) best = 0;
    return best < 0 ? NULL : (HMONITOR)(INT_PTR)(best+1);
}
static BOOL screen_info(HMONITOR m, MONITORINFO *info){ info->rcMonitor = screen[(INT_PTR)m-1]; return TRUE; }
#define MonitorFromRect(r, f) from_rect(r, f)
#define MonitorFromWindow(w, f) from_rect(&window, f)
#define GetMonitorInfoW(m, i) screen_info(m, i)
#define GetSystemMetrics(x) ((x) == SM_CMONITORS ? screens : 1920)
#define GetWindowRect(w, r) (*(r) = window, TRUE)
#define GetClientRect(w, r) (*(r) = (RECT){0, 0, window.right-window.left, window.bottom-window.top}, TRUE)
#define SetWindowPos(w, a, x, y, cx, cy, f) (moves++, window = (RECT){x, y, (x)+(cx), (y)+(cy)}, TRUE)
#define IsIconic(w) 0
#define wglGetCurrentContext() 0
#define glScissor(a, b, c, d) ((void)0)
#define glViewport(a, b, c, d) ((void)0)
#define SetCursorPos(x, y) TRUE
#define ClientToScreen(w, p) TRUE
#define ClipCursor(r) TRUE
#define MapWindowPoints(a, b, c, d) 0
'''

cases = r'''
static GameRect exact(int width, int height){
    RECT keep = offscreen; offscreen = (RECT){0};
    int ow = w, oh = h; GameRect c;
    fit_display(width, height); c = canvas;
    offscreen = keep; fit_display(ow, oh);
    return c;
}
/* Place the game on screen `on` and check the window, the drawn area and the mouse. */
static void place(int on, RECT expect, RECT hidden){
    window = screen[on]; moves = 0; display_placed = 0;
    w = window.right-window.left; h = window.bottom-window.top; fit_display(w, h);
    display_update(0);
    if(!EqualRect(&window, &expect))fprintf(stderr, "screen %d: window %ld,%ld,%ld,%ld expected %ld,%ld,%ld,%ld\n", on, window.left, window.top, window.right, window.bottom, expect.left, expect.top, expect.right, expect.bottom);
    assert(EqualRect(&window, &expect));
    assert(EqualRect(&offscreen, &hidden));
    int before = moves;
    for(int i=0; i<5; i++) display_update(1);         /* WM_MOVE after our own move */
    assert(moves == before);                            /* no resize loop */
    int sw = screen[on].right-screen[on].left, sh = screen[on].bottom-screen[on].top;
    GameRect fit = exact(sw, sh);
    assert(canvas.w == fit.w && canvas.h == fit.h);
    assert(canvas.x == fit.x+hidden.left && canvas.y == fit.y+hidden.bottom);
    assert(canvas_top() == h-canvas.y-canvas.h && canvas_top() >= hidden.top);
    assert(canvas.x+canvas.w <= w-hidden.right && canvas.y+canvas.h <= h-hidden.top);
    for(int i=0; i<game_width; i+=7){
        int y = i%320; POINT p = position_game(i, y), back;
        assert(p.x >= hidden.left && p.x < w-hidden.right && p.y >= hidden.top && p.y < h-hidden.bottom);
        assert(pointer_game(p.x, p.y, &back) && back.x == i && back.y == y);
    }
}
int main(void){
    game_width = 720; wnd = (HWND)1;
    /* One screen: the exact fit, unchanged. */
    screens = 1; screen[0] = (RECT){0, 0, 2560, 1440};
    place(0, screen[0], (RECT){0});
    assert(moves == 0);
    /* Side by side: one pixel below the screen. */
    screens = 2; screen[1] = (RECT){2560, 0, 4480, 1080};
    place(0, (RECT){0, 0, 2560, 1441}, (RECT){0, 0, 0, 1});
    place(1, (RECT){2560, 0, 4480, 1081}, (RECT){0, 0, 0, 1});
    /* Stacked: the top screen extends to the right instead. */
    screen[0] = (RECT){0, 0, 1920, 1080}; screen[1] = (RECT){0, 1080, 1920, 2160};
    place(0, (RECT){0, 0, 1921, 1080}, (RECT){0, 0, 1, 0});
    place(1, (RECT){0, 1080, 1920, 2161}, (RECT){0, 0, 0, 1});
    /* 2 x 2: the top left screen has neighbours below and right. */
    screens = 4; screen[2] = (RECT){1920, 0, 3840, 1080}; screen[3] = (RECT){1920, 1080, 3840, 2160};
    place(0, (RECT){0, -1, 1920, 1080}, (RECT){0, 1, 0, 0});
    place(3, (RECT){1920, 1080, 3840, 2161}, (RECT){0, 0, 0, 1});
    /* A screen with neighbours on all sides still avoids the exact fit. */
    screens = 5;
    screen[0] = (RECT){0, 0, 1920, 1080};
    screen[1] = (RECT){0, 1080, 1920, 2160}; screen[2] = (RECT){1920, 0, 3840, 1080};
    screen[3] = (RECT){0, -1080, 1920, 0}; screen[4] = (RECT){-1920, 0, 0, 1080};
    place(0, (RECT){0, 0, 1920, 1081}, (RECT){0, 0, 0, 1});
    /* Unplugging the second screen returns to the exact fit. */
    screens = 2; screen[0] = (RECT){0, 0, 2560, 1440}; screen[1] = (RECT){2560, 0, 4480, 1080};
    place(0, (RECT){0, 0, 2560, 1441}, (RECT){0, 0, 0, 1});
    screens = 1;
    display_update(1);
    assert(EqualRect(&window, &screen[0]) && !offscreen.bottom && canvas.h == exact(2560, 1440).h);
    /* Test runs keep the window they asked for. */
    preview = 0; screens = 2; window = (RECT){0, 0, 1280, 720}; display_placed = 0; moves = 0;
    display_update(0);
    assert(moves == 0 && EqualRect(&window, &((RECT){0, 0, 1280, 720})));
    /* Background frame cap. */
    preview = 1;
    focused = 1; rate = 0; assert(paced_rate() == 0);
    rate = 240; assert(paced_rate() == 240);
    focused = 0; assert(paced_rate() == 60);
    rate = 0; assert(paced_rate() == 60);
    rate = 30; assert(paced_rate() == 30);
    preview = 0; rate = 0; assert(paced_rate() == 0);
    return 0;
}
'''

def function(text, start):
    i = text.index(start)
    return text[i:text.index('\n}', i)+2]

def test():
    display = (windows/'display.inc').read_text(encoding='utf8')
    pace = (windows/'pace.inc').read_text(encoding='utf8')
    cap = pace[pace.index('enum {BACKGROUND_FPS'):pace.index('\n}', pace.index('static u32 paced_rate'))+2]
    assert 'u32 pace=paced_rate();' in pace and 'deadline+=1./pace;' in pace
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp)/'screens.c'
        src.write_text(stubs+'static int focused; static u32 rate;\n'+display+'\n'+cap+'\n'+cases, encoding='utf8')
        exe = src.with_suffix('.exe')
        subprocess.run([os.environ.get('CC', 'clang'), '-std=c17', '-D_CRT_SECURE_NO_WARNINGS', '-Wno-macro-redefined', str(src), '-o', str(exe), '-luser32'], check=True)
        subprocess.run([str(exe)], check=True)
    print('PASS one screen keeps the exact fit; several screens extend one pixel off an edge with no neighbour, '
          'without resize loops, with the game and mouse inside the visible area; background cap 60 FPS')

if __name__ == '__main__':
    test()
