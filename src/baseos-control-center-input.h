#ifndef BASEOS_CONTROL_CENTER_INPUT_H
#define BASEOS_CONTROL_CENTER_INPUT_H

#include <linux/input.h>

/*
 * Input mapping for AISLPC Pocket AIS (RK3562), verified against rk3562-ais.dtb:
 *   BTN_L1      = 0x136 (BTN_TL)        GPIO1
 *   BTN_R1      = 0x137 (BTN_TR)        GPIO1
 *   BTN_SELECT  = 0x13a (BTN_SELECT)    GPIO1
 *   BTN_START   = 0x13b (BTN_START)     GPIO1
 *   BTN_HOME    = 0x13c (BTN_MODE)      GPIO1
 *   BTN_FN/BACK = 0x2c0 (BTN_TRIGGER_HAPPY1) GPIO2_A0 (also U-Boot eMMC boot key)
 *   BTN_A       = 0x131 (BTN_EAST)      GPIO1
 *   BTN_B       = 0x130 (BTN_SOUTH)     ADC
 *   BTN_X       = 0x133 (BTN_NORTH)     ADC
 *   BTN_Y       = 0x134 (BTN_WEST)      ADC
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

/* Hold L1 or R1 at boot to enter BaseOS Multi-Frontend Control Center. */
static inline int baseos_is_boot_selector_key(int code)
{
    return code == BTN_TL || code == BTN_TR;
}

/* Hold HOME at boot for USB storage mode (BACK is reserved for eMMC stock boot). */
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

/* Convert Hall-effect analog trigger EV_ABS value into digital press edge if needed. */
static inline int baseos_hall_trigger_digital(int value, int threshold)
{
    return value >= threshold ? 1 : 0;
}

#endif /* BASEOS_CONTROL_CENTER_INPUT_H */
