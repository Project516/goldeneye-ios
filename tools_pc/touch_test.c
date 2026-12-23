/*
 * Tests for port/src/touch_core.c.
 *
 *   cc -Iport/include tools_pc/touch_test.c port/src/touch_core.c -o /tmp/touch_test && /tmp/touch_test
 */

#include <math.h>
#include <stdio.h>

#include "touch.h"

#define W 852.0f

static int s_failed;

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #cond); s_failed = 1; } \
} while (0)

static TouchState readState(void)
{
    TouchState s;
    touchCoreRead(&s);
    return s;
}

static int pressed(TouchState s, int button)
{
    return (s.buttons >> button) & 1u;
}

static void begin(enum TouchMode mode)
{
    touchCoreSetWidth(W);
    touchCoreSetMode(mode);
    touchCoreReset();
}

static void shapeOf(int button, float *x, float *y)
{
    TouchShape s[TOUCH_MAX_SHAPES];
    int n = touchCoreShapes(s);
    *x = *y = -1.0f;
    for (int i = 0; i < n; i++) {
        if (s[i].button == button) { *x = s[i].x; *y = s[i].y; }
    }
}

static void stickFollowsThumbAndRecenters(void)
{
    begin(TOUCH_MODE_GAME);
    touchCoreFinger(1, TOUCH_DOWN, 100, 200);
    CHECK(readState().stickX == 0.0f);
    touchCoreFinger(1, TOUCH_MOVE, 100, 172);
    CHECK(fabsf(readState().stickY + 0.5f) < 0.01f);
    touchCoreFinger(1, TOUCH_MOVE, 400, 200);
    CHECK(fabsf(readState().stickX - 1.0f) < 0.01f);
    touchCoreFinger(1, TOUCH_UP, 400, 200);
    CHECK(readState().stickX == 0.0f);
}

static void dragLooksOnce(void)
{
    begin(TOUCH_MODE_GAME);
    touchCoreFinger(1, TOUCH_DOWN, 500, 100);
    touchCoreFinger(1, TOUCH_MOVE, 520, 90);
    TouchState s = readState();
    CHECK(s.lookX == 20.0f && s.lookY == -10.0f);
    CHECK(readState().lookX == 0.0f);
}

static void fireWhileLookingAndMoving(void)
{
    float x, y;
    begin(TOUCH_MODE_GAME);
    shapeOf(TOUCH_FIRE, &x, &y);
    touchCoreFinger(1, TOUCH_DOWN, 100, 250);
    touchCoreFinger(1, TOUCH_MOVE, 100, 150);
    touchCoreFinger(2, TOUCH_DOWN, x, y);
    touchCoreFinger(2, TOUCH_MOVE, x - 30, y);
    TouchState s = readState();
    CHECK(pressed(s, TOUCH_FIRE));
    CHECK(s.lookX == -30.0f);
    CHECK(s.stickY < -0.99f);
    touchCoreFinger(2, TOUCH_UP, x - 30, y);
    CHECK(!pressed(readState(), TOUCH_FIRE));
}

static void aimToggles(void)
{
    float x, y;
    begin(TOUCH_MODE_GAME);
    shapeOf(TOUCH_AIM, &x, &y);
    touchCoreFinger(1, TOUCH_DOWN, x, y);
    touchCoreFinger(1, TOUCH_UP, x, y);
    CHECK(pressed(readState(), TOUCH_AIM));
    CHECK(pressed(readState(), TOUCH_AIM));
    touchCoreFinger(1, TOUCH_DOWN, x, y);
    touchCoreFinger(1, TOUCH_UP, x, y);
    CHECK(!pressed(readState(), TOUCH_AIM));
}

static void quickTapIsNotLost(void)
{
    float x, y;
    begin(TOUCH_MODE_GAME);
    shapeOf(TOUCH_RELOAD, &x, &y);
    touchCoreFinger(1, TOUCH_DOWN, x, y);
    touchCoreFinger(1, TOUCH_UP, x, y);
    CHECK(pressed(readState(), TOUCH_RELOAD));
    CHECK(!pressed(readState(), TOUCH_RELOAD));
}

static void modeChangeReleasesEverything(void)
{
    float x, y;
    begin(TOUCH_MODE_GAME);
    shapeOf(TOUCH_AIM, &x, &y);
    touchCoreFinger(1, TOUCH_DOWN, x, y);
    touchCoreFinger(2, TOUCH_DOWN, 100, 250);
    touchCoreFinger(2, TOUCH_MOVE, 100, 150);
    touchCoreSetMode(TOUCH_MODE_WATCH);
    TouchState s = readState();
    CHECK(s.buttons == 0 && s.stickY == 0.0f);
    touchCoreFinger(2, TOUCH_MOVE, 100, 100);
    CHECK(readState().stickY == 0.0f);
    shapeOf(TOUCH_FIRE, &x, &y);
    CHECK(x < 0.0f);
}

static void menuDragDoesNotLook(void)
{
    begin(TOUCH_MODE_MENU);
    touchCoreFinger(1, TOUCH_DOWN, 500, 100);
    touchCoreFinger(1, TOUCH_MOVE, 560, 100);
    CHECK(readState().lookX == 0.0f);
}

static void buttonsFitEveryScreen(void)
{
    const float widths[] = { 524.0f, 699.0f, 852.0f, 874.0f };   /* iPad to iPhone Pro Max */
    for (int mode = TOUCH_MODE_GAME; mode <= TOUCH_MODE_MENU; mode++) {
        for (int w = 0; w < 4; w++) {
            TouchShape s[TOUCH_MAX_SHAPES];
            begin((enum TouchMode)mode);
            touchCoreSetWidth(widths[w]);
            int n = touchCoreShapes(s);
            for (int i = 0; i < n; i++) {
                CHECK(s[i].x - s[i].r >= 0 && s[i].x + s[i].r <= widths[w]);
                CHECK(s[i].y - s[i].r >= 0 && s[i].y + s[i].r <= TOUCH_H);
                if (s[i].kind != TOUCH_SHAPE_BUTTON) continue;
                for (int j = i + 1; j < n; j++) {
                    CHECK(hypotf(s[i].x - s[j].x, s[i].y - s[j].y) > s[i].r + s[j].r);
                }
            }
        }
    }
}

int main(void)
{
    stickFollowsThumbAndRecenters();
    dragLooksOnce();
    fireWhileLookingAndMoving();
    aimToggles();
    quickTapIsNotLost();
    modeChangeReleasesEverything();
    menuDragDoesNotLook();
    buttonsFitEveryScreen();
    puts(s_failed ? "touch tests failed" : "touch tests passed");
    return s_failed;
}
