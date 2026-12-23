/* Touch layout and finger tracking. See port/include/touch.h. */

#include "touch.h"

#define MAX_FINGERS 10
#define STICK_X     146.0f
#define STICK_Y     280.0f
#define STICK_R     56.0f
#define KNOB_R      25.0f
/* Fingers land a little outside the drawn circle. */
#define HIT_SLOP    8.0f

enum Role { ROLE_NONE, ROLE_STICK, ROLE_LOOK, ROLE_BUTTON };

typedef struct Finger {
    long long id;
    enum Role role;
    int button;
    float x, y;
} Finger;

/* x < 0 counts from the right edge. */
static const struct { float x, y, r; unsigned modes; } kButtons[TOUCH_BUTTON_COUNT] = {
#define GAME  (1u << TOUCH_MODE_GAME)
#define WATCH (1u << TOUCH_MODE_WATCH)
#define MENU  (1u << TOUCH_MODE_MENU)
    [TOUCH_FIRE]    = { -114.0f, 270.0f, 39.0f, GAME },
    [TOUCH_AIM]     = { -206.0f, 312.0f, 30.0f, GAME },
    [TOUCH_USE]     = { -198.0f, 226.0f, 25.0f, GAME },
    [TOUCH_RELOAD]  = { -110.0f, 180.0f, 28.0f, GAME },
    [TOUCH_SWAP]    = { -180.0f, 156.0f, 27.0f, GAME },
    [TOUCH_CROUCH]  = {  258.0f, 334.0f, 28.0f, GAME },
    [TOUCH_SELECT]  = { -114.0f, 270.0f, 39.0f, WATCH | MENU },
    [TOUCH_BACK]    = { -206.0f, 312.0f, 30.0f, WATCH | MENU },
    [TOUCH_OPTIONS] = {  -86.0f,  44.0f, 28.0f, MENU },
    [TOUCH_PAUSE]   = {  -82.0f,  44.0f, 22.0f, GAME | WATCH },
#undef GAME
#undef WATCH
#undef MENU
};

static Finger s_fingers[MAX_FINGERS];
static float s_width = 852.0f;
static enum TouchMode s_mode = TOUCH_MODE_MENU;
static float s_stickOriginX, s_stickOriginY;
static float s_stickX, s_stickY;
static float s_lookX, s_lookY;
static unsigned s_tapped;   /* pressed since the last read, even if released */
static int s_aimOn;

static float buttonX(int b)
{
    return kButtons[b].x < 0.0f ? s_width + kButtons[b].x : kButtons[b].x;
}

static int buttonShown(int b)
{
    return (kButtons[b].modes >> s_mode) & 1u;
}

static Finger *fingerFind(long long id)
{
    for (int i = 0; i < MAX_FINGERS; i++) {
        if (s_fingers[i].role != ROLE_NONE && s_fingers[i].id == id) return &s_fingers[i];
    }
    return 0;
}

static Finger *fingerWithRole(enum Role role)
{
    for (int i = 0; i < MAX_FINGERS; i++) {
        if (s_fingers[i].role == role) return &s_fingers[i];
    }
    return 0;
}

static unsigned heldButtons(void)
{
    unsigned held = 0;
    for (int i = 0; i < MAX_FINGERS; i++) {
        if (s_fingers[i].role == ROLE_BUTTON && s_fingers[i].button != TOUCH_AIM) {
            held |= 1u << s_fingers[i].button;
        }
    }
    return held | (s_aimOn ? 1u << TOUCH_AIM : 0u);
}

void touchCoreReset(void)
{
    for (int i = 0; i < MAX_FINGERS; i++) s_fingers[i].role = ROLE_NONE;
    s_stickX = s_stickY = 0.0f;
    s_lookX = s_lookY = 0.0f;
    s_tapped = 0;
    s_aimOn = 0;
}

void touchCoreSetWidth(float width)
{
    s_width = width;
}

float touchCoreWidth(void)
{
    return s_width;
}

void touchCoreSetMode(enum TouchMode mode)
{
    if (mode == s_mode) return;
    s_mode = mode;
    /* A finger still down belonged to a button that is no longer shown. */
    touchCoreReset();
}

static void stickMove(float x, float y)
{
    float dx = (x - s_stickOriginX) / STICK_R;
    float dy = (y - s_stickOriginY) / STICK_R;
    float len = __builtin_sqrtf(dx * dx + dy * dy);
    if (len > 1.0f) {
        dx /= len;
        dy /= len;
    }
    s_stickX = dx;
    s_stickY = dy;
}

static int buttonAt(float x, float y)
{
    int best = -1;
    float bestGap = HIT_SLOP;
    for (int b = 0; b < TOUCH_BUTTON_COUNT; b++) {
        if (!buttonShown(b)) continue;
        float dx = x - buttonX(b), dy = y - kButtons[b].y;
        float gap = __builtin_sqrtf(dx * dx + dy * dy) - kButtons[b].r;
        if (gap <= bestGap) {
            bestGap = gap;
            best = b;
        }
    }
    return best;
}

static void fingerDown(long long id, float x, float y)
{
    Finger *f = fingerFind(id);
    if (!f) f = fingerWithRole(ROLE_NONE);
    if (!f) return;

    f->id = id;
    f->x = x;
    f->y = y;
    f->button = buttonAt(x, y);
    if (f->button >= 0) {
        f->role = ROLE_BUTTON;
        if (f->button == TOUCH_AIM) s_aimOn = !s_aimOn;
        else s_tapped |= 1u << f->button;
    } else if (x < s_width * 0.5f && !fingerWithRole(ROLE_STICK)) {
        /* The stick centers on the thumb, so the player need not look for it. */
        f->role = ROLE_STICK;
        s_stickOriginX = x;
        s_stickOriginY = y;
        stickMove(x, y);
    } else {
        f->role = ROLE_LOOK;
    }
}

void touchCoreFinger(long long id, enum TouchPhase phase, float x, float y)
{
    if (phase == TOUCH_DOWN) {
        fingerDown(id, x, y);
        return;
    }

    Finger *f = fingerFind(id);
    if (!f) return;

    if (f->role == ROLE_STICK) {
        stickMove(x, y);
    } else if (s_mode == TOUCH_MODE_GAME) {
        /* Dragging from a button also looks, so the player can track while firing. */
        s_lookX += x - f->x;
        s_lookY += y - f->y;
    }
    f->x = x;
    f->y = y;

    if (phase == TOUCH_UP) {
        if (f->role == ROLE_STICK) s_stickX = s_stickY = 0.0f;
        f->role = ROLE_NONE;
    }
}

void touchCoreRead(TouchState *out)
{
    out->stickX = s_stickX;
    out->stickY = s_stickY;
    out->lookX = s_lookX;
    out->lookY = s_lookY;
    out->buttons = heldButtons() | s_tapped;
    s_lookX = s_lookY = 0.0f;
    s_tapped = 0;
}

int touchCoreShapes(TouchShape *out)
{
    int n = 0;
    const int held = fingerWithRole(ROLE_STICK) != 0;
    const float x = held ? s_stickOriginX : STICK_X;
    const float y = held ? s_stickOriginY : STICK_Y;
    const unsigned lit = heldButtons();

    out[n++] = (TouchShape){ x, y, STICK_R, TOUCH_SHAPE_RING, -1, held };
    out[n++] = (TouchShape){ x + s_stickX * STICK_R, y + s_stickY * STICK_R, KNOB_R,
                             TOUCH_SHAPE_KNOB, -1, held };
    for (int b = 0; b < TOUCH_BUTTON_COUNT; b++) {
        if (!buttonShown(b)) continue;
        out[n++] = (TouchShape){ buttonX(b), kButtons[b].y, kButtons[b].r,
                                 TOUCH_SHAPE_BUTTON, b, (int)((lit >> b) & 1u) };
    }
    return n;
}
