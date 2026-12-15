#ifndef BASEOS_CONTROL_CENTER_INPUT_H
#define BASEOS_CONTROL_CENTER_INPUT_H

#include <linux/input.h>

/*
 * Input mapping for AISLPC Pocket AIS (RK3562), verified against rk3562-ais.dtb:
 *   BTN_L1      = 0x136 (BTN_TL)             GPIO1
 *   BTN_R1      = 0x137 (BTN_TR)             GPIO1
 *   BTN_SELECT  = 0x13a (BTN_SELECT)         GPIO1
 *   BTN_START   = 0x13b (BTN_START)          GPIO1
 *   BTN_HOME    = 0x13c (BTN_MODE)           GPIO1
 *   BTN_FN/BACK = 0x2c0 (BTN_TRIGGER_HAPPY1) GPIO2_A0 (also U-Boot eMMC boot key)
 *   BTN_A       = 0x131 (BTN_EAST)           GPIO1
 *   BTN_B       = 0x130 (BTN_SOUTH)          ADC
 *   BTN_X       = 0x133 (BTN_NORTH)          ADC
 *   BTN_Y       = 0x134 (BTN_WEST)           ADC
 *   L2 / R2     = Hall-effect linear triggers (EV_ABS)
 */

#ifndef BTN_POCKET_AIS_BACK
#define BTN_POCKET_AIS_BACK 0x2c0
#endif

typedef struct {
    int hat_x;
    int hat_y;
    int l2_pressed;
    int r2_pressed;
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
