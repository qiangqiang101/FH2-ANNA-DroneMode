/* ANNA Drone Mode's interface for other platform mods: more input for the drone, from a keyboard
 * and mouse mod (FH2Mouse), on top of the controller's, and that mod's keys in the button help.
 *
 *   const DroneModeApi* drone = (const DroneModeApi*)api->get_interface(DRONEMODE_INTERFACE, 1);
 *   drone->set_input(my_input);
 *   drone->set_help_keys(&my_keys);
 *
 * Look it up after wait_for_mods; NULL without Drone Mode (1.1.0 or later). While the drone flies,
 * it calls the input function once a frame (on the game's camera thread), with `in` zeroed but for
 * its size; the function adds what its keys and mouse do. Keep it short.
 */
#ifndef DRONEMODE_H
#define DRONEMODE_H

#include <stdint.h>

#define DRONEMODE_INTERFACE "ANNADroneMode"

/* What was pressed since the last frame (DroneModeInput.pressed). */
#define DRONEMODE_PRESS_LEAVE       0x01u   /* B: the drone's over */
#define DRONEMODE_PRESS_TO_CAR      0x02u   /* Y: back to the car */
#define DRONEMODE_PRESS_LOOK_AT_CAR 0x04u   /* A: keep looking at the car, or stop */
#define DRONEMODE_PRESS_HELP        0x08u   /* View: hide / show the button help */
#define DRONEMODE_PRESS_RADIO_PREV  0x10u   /* D-pad left */
#define DRONEMODE_PRESS_RADIO_NEXT  0x20u   /* D-pad right */

typedef struct DroneModeInput {
    uint32_t size;      /* sizeof(DroneModeInput) */
    float forward;      /* -1..1, + forward (where the camera looks): the left stick's up */
    float right;        /* -1..1, + right: the left stick's right */
    float up;           /* -1..1, + up: RT less LT */
    float yaw;          /* radians to turn now, + right (a mouse's), on top of the right stick's */
    float pitch;        /* radians to turn now, + up; the drone's invert look and zoom apply to both */
    float zoom;         /* zoom now: the zoom's multiplied by exp(zoom) (+ in, - out) */
    int fast;           /* 1: faster (RB) */
    uint32_t pressed;   /* DRONEMODE_PRESS_* */
} DroneModeInput;

typedef void (*DroneModeInputFn)(DroneModeInput* in, float dt);

/* The button help's entries, left to right (DroneModeHelpKeys.pictures). */
enum {
    DRONEMODE_HELP_MOVE,          /* left stick */
    DRONEMODE_HELP_LOOK,          /* right stick */
    DRONEMODE_HELP_DOWN_UP,       /* LT, RT */
    DRONEMODE_HELP_FASTER,        /* RB */
    DRONEMODE_HELP_ZOOM,          /* d-pad up / down */
    DRONEMODE_HELP_RADIO,         /* d-pad left / right */
    DRONEMODE_HELP_TO_CAR,        /* Y */
    DRONEMODE_HELP_LOOK_AT_CAR,   /* A */
    DRONEMODE_HELP_HIDE,          /* View */
    DRONEMODE_HELP_EXIT,          /* B */
    DRONEMODE_HELP_COUNT
};

/* What a picture is (DroneModePicture.kind): a key's picture, or a mouse the drone draws. */
enum {
    DRONEMODE_PICTURE_KEY,           /* `pixels` */
    DRONEMODE_PICTURE_MOUSE,         /* a mouse, moved */
    DRONEMODE_PICTURE_MOUSE_WHEEL,   /* its wheel */
    DRONEMODE_PICTURE_MOUSE_LEFT,    /* its left button */
    DRONEMODE_PICTURE_MOUSE_RIGHT    /* its right button */
};

typedef struct DroneModePicture {
    int kind;                 /* DRONEMODE_PICTURE_* */
    int width, height;        /* a key's: drawn as high as the pad's buttons, as wide as it is for that */
    const uint32_t* pixels;   /* a key's: premultiplied BGRA (0xAARRGGBB), rows top down; it must stay */
} DroneModePicture;

typedef struct DroneModeHelpKeys {
    uint32_t size;   /* sizeof(DroneModeHelpKeys) */
    /* 0 while the pad's buttons are to show (the pad was used last); else a number that changes
       whenever the pictures do (a key set to another). Asked a few times a second, on the button
       help's thread. */
    uint32_t (*shown)(void);
    /* Entry `item`'s pictures (DRONEMODE_HELP_*), up to `max` of them into `out`: how many. 0 shows
       the pad's button there. Asked when the button help's drawn, on its thread. */
    int (*pictures)(int item, DroneModePicture* out, int max);
} DroneModeHelpKeys;

typedef struct DroneModeApi {
    uint32_t size;   /* sizeof(DroneModeApi) */
    /* ---- version 1 ---- */
    /* 1 while the drone flies and has the controls: not while the pause or a menu is in front of
       it (then the keys and mouse are the menu's). Any thread. */
    int (*is_flying)(void);
    /* The function asked for input each frame while it flies (NULL: none). One at a time: the
       last one set. Any thread. */
    void (*set_input)(DroneModeInputFn fn);
    /* The keys to show in the button help instead of the pad's buttons, while `shown` says so
       (NULL: the pad's always). It must stay. One at a time: the last one set. Any thread. */
    void (*set_help_keys)(const DroneModeHelpKeys* keys);
} DroneModeApi;

#endif
