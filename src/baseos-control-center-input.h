#ifndef BASEOS_CONTROL_CENTER_INPUT_H
#define BASEOS_CONTROL_CENTER_INPUT_H

#include <linux/input.h>
#include <stddef.h>

/*
 * Input mapping for AISLPC Pocket AIS (RK3562), verified against rk3562-ais.dtb:
 *   BTN_L1      = 0x136 (BTN_TL)             GPIO1
 *   BTN_R1      = 0x137 (BTN_TR)             GPIO1
 *   BTN_SELECT  = 0x13a (BTN_SELECT)         GPIO1
 *   BTN_START   = 0x13b (BTN_START)          GPIO1
 *   BTN_HOME    = 0x13c (BTN_MODE)           GPIO1 (reserved for USB Mass Storage)
 *   BTN_FN/BACK = 0x2c0 (BTN_TRIGGER_HAPPY1) GPIO2_A0 (reserved for U-Boot eMMC boot)
 *   BTN_A       = 0x131 (BTN_EAST)           GPIO1
 *   BTN_B       = 0x130 (BTN_SOUTH)          ADC
 *   BTN_X       = 0x133 (BTN_NORTH)          ADC
 *   BTN_Y       = 0x134 (BTN_WEST)           ADC
 *   L2 / R2     = Hall-effect linear triggers (EV_ABS)
 *   Sticks      = Standard rk3562-joystick ABS_X/ABS_Y (L), ABS_RX/ABS_RY (R)
 */

#ifndef BTN_POCKET_AIS_BACK
#define BTN_POCKET_AIS_BACK 0x2c0
#endif

#define BASEOS_TEST_AXIS_LX_NEG (KEY_MAX + 1)
#define BASEOS_TEST_AXIS_LX_POS (KEY_MAX + 2)
#define BASEOS_TEST_AXIS_LY_NEG (KEY_MAX + 3)
#define BASEOS_TEST_AXIS_LY_POS (KEY_MAX + 4)
#define BASEOS_TEST_AXIS_RX_NEG (KEY_MAX + 5)
#define BASEOS_TEST_AXIS_RX_POS (KEY_MAX + 6)
#define BASEOS_TEST_AXIS_RY_NEG (KEY_MAX + 7)
#define BASEOS_TEST_AXIS_RY_POS (KEY_MAX + 8)

typedef struct {
    int enabled;
    int code;
    int center;
    int half_span;
    int enter_dz;
    int exit_dz;
    int dir;
} BaseOSStickAxis;

typedef struct {
    int hat_x;
    int hat_y;
    int l2_pressed;
    int r2_pressed;
    BaseOSStickAxis axes[4];
} BaseOSInputState;

static inline int baseos_is_boot_selector_key(int code)
{
    return code == BTN_TL || code == BTN_TR;
}

static inline int baseos_is_usb_storage_key(int code)
{
    return code == BTN_MODE;
}

static inline int baseos_is_back_key(int code)
{
    return code == BTN_POCKET_AIS_BACK || code == KEY_BACK;
}

static inline int baseos_is_select_key(int code)
{
    return code == BTN_SELECT;
}

static inline int baseos_is_start_key(int code)
{
    return code == BTN_START;
}

static inline int baseos_is_button_test_exit_chord(int select_down, int start_down)
{
    return select_down && start_down;
}

static inline int baseos_hall_trigger_digital(int value, int threshold)
{
    return value >= threshold ? 1 : 0;
}

/*
 * Initialize an analog stick axis from EVIOCGABS (min, max, flat) with a
 * 35% enter / 21% exit hysteresis deadzone to suppress idle jitter and
 * return-to-center noise in button-test mode.
 */
static inline void baseos_init_stick_axis(BaseOSStickAxis *ax,
                                          int code,
                                          int min_v,
                                          int max_v,
                                          int flat)
{
    int half_span;
    if (!ax) return;
    ax->enabled = 1;
    ax->code = code;
    ax->dir = 0;
    if (max_v > min_v) {
        int64_t span = ((int64_t)max_v - (int64_t)min_v) / 2;
        half_span = span > 1073741823LL ? 1073741823 : (int)span;
        ax->center = (int)((int64_t)min_v + span);
    } else {
        half_span = 4096;
        ax->center = 0;
    }
    if (half_span < 16) half_span = 1024;
    ax->half_span = half_span;
    ax->enter_dz = (int)(((int64_t)half_span * 35) / 100);
    if (flat > ax->enter_dz) ax->enter_dz = flat;
    if (ax->enter_dz < 1) ax->enter_dz = 1;
    ax->exit_dz = (int)(((int64_t)ax->enter_dz * 60) / 100);
}

static inline void baseos_reset_stick_state(BaseOSInputState *state)
{
    if (!state) return;
    for (int i = 0; i < 4; ++i)
        state->axes[i].dir = 0;
}

/*
 * Map an EV_ABS stick event with 35%/21% deadzone + hysteresis.
 * Returns BASEOS_TEST_AXIS_{LX,LY,RX,RY}_{NEG,POS} only when an axis crosses
 * into a new non-zero direction beyond enter_dz.
 */
static inline int baseos_map_stick_event(BaseOSInputState *state,
                                         unsigned int code,
                                         int value)
{
    if (!state) return -1;
    for (int i = 0; i < 4; ++i) {
        BaseOSStickAxis *ax = &state->axes[i];
        int64_t delta, mag;
        int new_dir;
        if (!ax->enabled || ax->code != (int)code) continue;
        delta = (int64_t)value - (int64_t)ax->center;
        mag = delta < 0 ? -delta : delta;
        new_dir = ax->dir;
        if (mag >= ax->enter_dz)
            new_dir = delta < 0 ? -1 : 1;
        else if (mag <= ax->exit_dz)
            new_dir = 0;
        if (new_dir == ax->dir) return -1;
        ax->dir = new_dir;
        if (new_dir == 0) return -1;
        return BASEOS_TEST_AXIS_LX_NEG + i * 2 + (new_dir > 0 ? 1 : 0);
    }
    return -1;
}

/*
 * Map a normalized UI key code to the canonical selector_key token stored in
 * baseos.conf. Returns NULL for reserved keys:
 *   - HOME (BTN_MODE): reserved for USB Mass Storage mode
 *   - BACK (BTN_POCKET_AIS_BACK / KEY_BACK): reserved for U-Boot eMMC switch
 *   - Analog sticks and L3/R3: excluded from cold-boot hotkey binding
 */
static inline const char *baseos_key_to_selector_token(int key, int h700_layout)
{
    if (key == BTN_MODE || key == BTN_POCKET_AIS_BACK || key == KEY_BACK)
        return NULL;
    if (h700_layout) {
        if (key == BTN_TL2) return NULL;
        switch (key) {
        case BTN_WEST: return "L1";
        case BTN_Z: return "R1";
        case BTN_SELECT: return "L2";
        case BTN_START: return "R2";
        case BTN_TL: return "SELECT";
        case BTN_TR: return "START";
        case BTN_SOUTH: return "A";
        case BTN_EAST: return "B";
        case BTN_NORTH: return "X";
        case BTN_C: return "Y";
        case KEY_UP: case BTN_DPAD_UP: return "UP";
        case KEY_DOWN: case BTN_DPAD_DOWN: return "DOWN";
        case KEY_LEFT: case BTN_DPAD_LEFT: return "LEFT";
        case KEY_RIGHT: case BTN_DPAD_RIGHT: return "RIGHT";
        case KEY_VOLUMEUP: return "VOL_UP";
        case KEY_VOLUMEDOWN: return "VOL_DOWN";
        default: return NULL;
        }
    }
    switch (key) {
    case BTN_TL: return "L1";
    case BTN_TR: return "R1";
    case BTN_TL2: return "L2";
    case BTN_TR2: return "R2";
    case BTN_SELECT: return "SELECT";
    case BTN_START: return "START";
    case BTN_EAST: return "A";
    case BTN_SOUTH: return "B";
    case BTN_NORTH: return "X";
    case BTN_WEST: return "Y";
    case KEY_UP: case BTN_DPAD_UP: return "UP";
    case KEY_DOWN: case BTN_DPAD_DOWN: return "DOWN";
    case KEY_LEFT: case BTN_DPAD_LEFT: return "LEFT";
    case KEY_RIGHT: case BTN_DPAD_RIGHT: return "RIGHT";
    case KEY_VOLUMEUP: return "VOL_UP";
    case KEY_VOLUMEDOWN: return "VOL_DOWN";
    default: return NULL;
    }
}

static inline int baseos_map_input_event(BaseOSInputState *state,
                                         unsigned int type,
                                         unsigned int code,
                                         int value)
{
    if (type == EV_KEY) {
        if (value != 1 && value != 2) return -1;
        switch (code) {
        case KEY_UP:
        case BTN_DPAD_UP: return KEY_UP;
        case KEY_DOWN:
        case BTN_DPAD_DOWN: return KEY_DOWN;
        case KEY_LEFT:
        case BTN_DPAD_LEFT: return KEY_LEFT;
        case KEY_RIGHT:
        case BTN_DPAD_RIGHT: return KEY_RIGHT;
        default: return (int)code;
        }
    }

    if (type == EV_ABS && state) {
        if (code == ABS_HAT0X) {
            int previous = state->hat_x;
            state->hat_x = value;
            if (value == 0 || value == previous) return -1;
            return value < 0 ? KEY_LEFT : KEY_RIGHT;
        }
        if (code == ABS_HAT0Y) {
            int previous = state->hat_y;
            state->hat_y = value;
            if (value == 0 || value == previous) return -1;
            return value < 0 ? KEY_UP : KEY_DOWN;
        }
    }
    return -1;
}

#endif /* BASEOS_CONTROL_CENTER_INPUT_H */
