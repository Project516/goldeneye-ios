/* Connects the touch controls to SDL. See port/include/touch.h. */

#include <SDL.h>

#include "platform.h"
#include "config.h"
#include "system.h"
#include "touch.h"

static int s_enabled = -1;          /* Input.TouchControls: -1 auto (iOS only), 0 off, 1 on */
static int s_lookSens = 100;        /* Input.TouchLookSens, percent */

/* Mouse pixels per point dragged at 100%. The game turns about 0.02 degrees per
 * mouse pixel, and a thumb has only half a phone screen to turn around in. */
#define LOOK_GAIN 15.0

static SDL_SpinLock s_lock;         /* guards touch_core.c: three threads use it */
static SDL_Joystick *s_joy;         /* the virtual gamepad while touch is in use */

PD_CONSTRUCTOR static void touchConfigInit(void)
{
    configRegisterInt("Input.TouchControls", &s_enabled, -1, 1);
    configRegisterInt("Input.TouchLookSens", &s_lookSens, 10, 500);
}

static int touchWanted(void)
{
#if defined(PLATFORM_IOS)
    return s_enabled != 0;
#else
    return s_enabled == 1;
#endif
}

void touchInit(void)
{
    if (!touchWanted()) return;
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    /* Swiping up from the bottom edge needs a second swipe to leave the game. */
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
}

int touchActive(void)
{
    return s_joy != NULL;
}

void touchPadsChanged(void)
{
    if (!touchWanted()) return;

    int realPad = 0;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i) && !SDL_JoystickIsVirtual(i)) realPad = 1;
    }

    if (realPad && s_joy) {
        SDL_JoystickID id = SDL_JoystickInstanceID(s_joy);
        SDL_JoystickClose(s_joy);
        s_joy = NULL;
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (SDL_JoystickGetDeviceInstanceID(i) == id) {
                SDL_JoystickDetachVirtual(i);
                break;
            }
        }
        SDL_AtomicLock(&s_lock);
        touchCoreReset();
        SDL_AtomicUnlock(&s_lock);
        sysLogPrintf(LOG_INFO, "touch: hidden, a gamepad is connected");
    } else if (!realPad && !s_joy) {
        int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
                                              SDL_CONTROLLER_AXIS_MAX,
                                              SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1, 0);
        if (index >= 0) s_joy = SDL_JoystickOpen(index);
        if (!s_joy) {
            sysLogPrintf(LOG_ERROR, "touch: no virtual gamepad: %s", SDL_GetError());
            return;
        }
        /* A trigger rests at the bottom of its axis, not the middle. */
        SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_JOYSTICK_AXIS_MIN);
        SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_JOYSTICK_AXIS_MIN);
        sysLogPrintf(LOG_INFO, "touch: on");
    }
}

void touchEvent(const SDL_Event *ev)
{
    enum TouchPhase phase;
    switch (ev->type) {
    case SDL_FINGERDOWN:   phase = TOUCH_DOWN; break;
    case SDL_FINGERMOTION: phase = TOUCH_MOVE; break;
    case SDL_FINGERUP:     phase = TOUCH_UP;   break;
    default: return;
    }
    if (!touchActive()) return;
    SDL_AtomicLock(&s_lock);
    touchCoreFinger(ev->tfinger.fingerId, phase,
                    ev->tfinger.x * touchCoreWidth(), ev->tfinger.y * TOUCH_H);
    SDL_AtomicUnlock(&s_lock);
}

void touchUpdate(enum TouchMode mode, double *dx, double *dy)
{
    static const struct { int touch, pad; } kMap[] = {
        { TOUCH_USE,     SDL_CONTROLLER_BUTTON_A },
        { TOUCH_SELECT,  SDL_CONTROLLER_BUTTON_A },
        { TOUCH_BACK,    SDL_CONTROLLER_BUTTON_B },
        { TOUCH_RELOAD,  SDL_CONTROLLER_BUTTON_X },
        { TOUCH_SWAP,    SDL_CONTROLLER_BUTTON_Y },
        { TOUCH_CROUCH,  SDL_CONTROLLER_BUTTON_LEFTSTICK },
        { TOUCH_PAUSE,   SDL_CONTROLLER_BUTTON_START },
        { TOUCH_OPTIONS, SDL_CONTROLLER_BUTTON_BACK },
    };
    TouchState st;
    unsigned pad = 0;

    if (!touchActive()) return;
    SDL_AtomicLock(&s_lock);
    touchCoreSetMode(mode);
    touchCoreRead(&st);
    SDL_AtomicUnlock(&s_lock);

    for (size_t i = 0; i < sizeof(kMap) / sizeof(kMap[0]); i++) {
        if (st.buttons & (1u << kMap[i].touch)) pad |= 1u << kMap[i].pad;
    }
    for (int b = 0; b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; b++) {
        SDL_JoystickSetVirtualButton(s_joy, b, (pad >> b) & 1u);
    }
    SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_LEFTX, (Sint16)(st.stickX * 32767.0f));
    SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_LEFTY, (Sint16)(st.stickY * 32767.0f));
    SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_TRIGGERRIGHT,
        st.buttons & (1u << TOUCH_FIRE) ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    SDL_JoystickSetVirtualAxis(s_joy, SDL_CONTROLLER_AXIS_TRIGGERLEFT,
        st.buttons & (1u << TOUCH_AIM) ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);

    *dx += st.lookX * LOOK_GAIN * s_lookSens / 100.0;
    *dy += st.lookY * LOOK_GAIN * s_lookSens / 100.0;
}

int touchFrameShapes(TouchShape *out, int pixelW, int pixelH)
{
    int n;
    if (!touchActive() || pixelH <= 0) return 0;
    SDL_AtomicLock(&s_lock);
    touchCoreSetWidth(TOUCH_H * (float)pixelW / (float)pixelH);
    n = touchCoreShapes(out);
    SDL_AtomicUnlock(&s_lock);
    return n;
}
