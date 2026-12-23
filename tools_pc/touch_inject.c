/*
 * Feeds simulated fingers to the Linux build, to test the touch controls
 * without a touchscreen.
 *
 *   gcc -shared -fPIC tools_pc/touch_inject.c -o /tmp/touch_inject.so -ldl
 *   LD_PRELOAD=/tmp/touch_inject.so TOUCHSCRIPT="16000:d:1:.87:.69,16500:u:1:.87:.69" ./ge007.x86_64
 *
 * TOUCHSCRIPT is a list of ms:phase:finger:x:y. The phase is d (down), m (move)
 * or u (up), and x and y are 0..1 across the window. Set
 * Input.TouchControls = 1 in data/ge007.ini first.
 */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int SDL_PollEvent(SDL_Event *ev)
{
    static int (*real)(SDL_Event *);
    static const char *at;
    static Uint64 start;
    static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    int got = 0;

    pthread_mutex_lock(&mu);
    if (!real) {
        real = dlsym(RTLD_NEXT, "SDL_PollEvent");
        at = getenv("TOUCHSCRIPT");
        start = SDL_GetTicks64();
    }
    long ms; char ph; int id; float x, y;
    if (ev && at && sscanf(at, "%ld:%c:%d:%f:%f", &ms, &ph, &id, &x, &y) == 5 &&
        SDL_GetTicks64() - start >= (Uint64)ms) {
        memset(ev, 0, sizeof(*ev));
        ev->type = ph == 'd' ? SDL_FINGERDOWN : ph == 'u' ? SDL_FINGERUP : SDL_FINGERMOTION;
        ev->tfinger.fingerId = id;
        ev->tfinger.x = x;
        ev->tfinger.y = y;
        at = strchr(at, ',');
        if (at) at++;
        got = 1;
    }
    pthread_mutex_unlock(&mu);
    return got ? 1 : real(ev);
}
