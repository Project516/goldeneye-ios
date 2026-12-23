#ifndef PORT_TOUCH_H
#define PORT_TOUCH_H

/*
 * On-screen touch controls.
 *
 * touch_core.c holds the layout and finger tracking and uses no SDL or game
 * code, so tools_pc/touch_test.c can test it. touch.c connects it to SDL: the
 * stick and buttons become a virtual gamepad, and dragging becomes mouse motion.
 *
 * Positions are in points on a screen TOUCH_H points tall. The width follows
 * the screen's aspect ratio.
 */

#ifdef __cplusplus
extern "C" {
#endif

#define TOUCH_H 393.0f

enum TouchMode {
    TOUCH_MODE_GAME,    /* in a level */
    TOUCH_MODE_WATCH,   /* paused, watch menu open */
    TOUCH_MODE_MENU     /* front end or options overlay */
};

/* Also the row order of the label atlas in touch_labels.h. */
enum TouchButton {
    TOUCH_FIRE, TOUCH_AIM, TOUCH_USE, TOUCH_RELOAD, TOUCH_SWAP, TOUCH_CROUCH,
    TOUCH_SELECT, TOUCH_BACK, TOUCH_OPTIONS,
    TOUCH_PAUSE,        /* drawn as two bars, so it has no label */
    TOUCH_BUTTON_COUNT
};

enum TouchPhase { TOUCH_DOWN, TOUCH_MOVE, TOUCH_UP };

enum TouchShapeKind { TOUCH_SHAPE_BUTTON, TOUCH_SHAPE_RING, TOUCH_SHAPE_KNOB };

typedef struct TouchShape {
    float x, y, r;
    int kind;
    int button;     /* TouchButton for buttons, else -1 */
    int lit;        /* held, or Aim switched on */
} TouchShape;

#define TOUCH_MAX_SHAPES (TOUCH_BUTTON_COUNT + 2)

typedef struct TouchState {
    float stickX, stickY;       /* -1..1, down is positive */
    float lookX, lookY;         /* points dragged since the last read */
    unsigned buttons;           /* bit per TouchButton */
} TouchState;

void touchCoreReset(void);
void touchCoreSetWidth(float width);
float touchCoreWidth(void);
void touchCoreSetMode(enum TouchMode mode);
void touchCoreFinger(long long id, enum TouchPhase phase, float x, float y);
/* Returns the current state and clears the drag distance and finished taps. */
void touchCoreRead(TouchState *out);
int  touchCoreShapes(TouchShape *out);

/* touch.c */
union SDL_Event;
void touchInit(void);
/* Shows or hides the controls. Call before opening gamepads. */
void touchPadsChanged(void);
int  touchActive(void);
/* Handles finger events and ignores the rest. */
void touchEvent(const union SDL_Event *ev);
/* Feeds the virtual gamepad and adds the drag to *dx and *dy. */
void touchUpdate(enum TouchMode mode, double *dx, double *dy);
/* Called on the render thread for each frame shown. Returns the shape count. */
int  touchFrameShapes(TouchShape *out, int pixelW, int pixelH);

#ifdef __cplusplus
}
#endif

#endif /* PORT_TOUCH_H */
