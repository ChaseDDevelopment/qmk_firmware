// Copyright 2023 QMK
// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdio.h>
#include QMK_KEYBOARD_H
#include "wait.h"

#ifndef MIN
#define MIN(a,b) ((a)<(b)?(a):(b))
#endif

// RGB Matrix settings for per-key lighting
#ifdef RGB_MATRIX_ENABLE
#define RGB_MATRIX_INDICATOR_BRIGHTNESS 30
#endif

enum sofle_layers {
    _QWERTY,
    _LOWER,
    _RAISE,
    _GAMING,
    _GAMING_FKEYS,
    _EMPTY1,
    _EMPTY2,
    _ADJUST,
};

// Internal guard to allow firmware to clear Caps Lock while blocking all other sources
static bool allow_caps_toggle_internal = false;
static bool caps_seen_on = false;
static bool physical_lshift_down = false;
static bool physical_rshift_down = false;
static uint32_t shift_stuck_since = 0;

enum custom_keycodes {
    KC_PRVWD = QK_USER,
    KC_NXTWD,
    KC_LSTRT,
    KC_LEND,
    RGB_SOFT_OFF,
};

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
/*
 * QWERTY
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |  `   |   1  |   2  |   3  |   4  |   5  |                    |   6  |   7  |   8  |   9  |   0  |  `   |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | ESC  |   Q  |   W  |   E  |   R  |   T  |                    |   Y  |   U  |   I  |   O  |   P  | Bspc |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | Tab  |   A  |   S  |   D  |   F  |   G  |-------.    ,-------|   H  |   J  |   K  |   L  |   ;  |  '   |
 * |------+------+------+------+------+------|  MUTE |    |       |------+------+------+------+------+------|
 * |LShift|   Z  |   X  |   C  |   V  |   B  |-------|    |-------|   N  |   M  |   ,  |   .  |   /  |RShift|
 * `-----------------------------------------/       /     \      \-----------------------------------------'
 *            | LGUI | LAlt | LCTR |LOWER | /Enter  /       \Space \  |RAISE | RCTR | RAlt | RGUI |
 *            |      |      |      |      |/       /         \      \ |      |      |      |      |
 *            `----------------------------------'           '------''---------------------------'
 */

[_QWERTY] = LAYOUT(
  KC_GRV,   KC_1,   KC_2,    KC_3,    KC_4,    KC_5,                     KC_6,    KC_7,    KC_8,    KC_9,    KC_0,  KC_GRV,
  KC_TAB,   KC_Q,   KC_W,    KC_E,    KC_R,    KC_T,                     KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,  KC_BSPC,
  KC_ESC,   KC_A,   KC_S,    KC_D,    KC_F,    KC_G,                     KC_H,    KC_J,    KC_K,    KC_L, KC_SCLN,  KC_QUOT,
  KC_LSFT,  KC_Z,   KC_X,    KC_C,    KC_V,    KC_B, KC_MUTE,     KC_MPLY,KC_N,    KC_M, KC_COMM,  KC_DOT, KC_SLSH,  KC_RSFT,
                 KC_LGUI,KC_LALT,KC_LCTL, MO(_LOWER), KC_ENT,      KC_SPC,  MO(_RAISE), KC_RCTL, KC_RALT, KC_RGUI
),
/* LOWER
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      |  F1  |  F2  |  F3  |  F4  |  F5  |                    |  F6  |  F7  |  F8  |  F9  | F10  | F11  |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |                    | Home | PgUp |      |      |      | F12  |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |-------.    ,-------|      | Left | Down |  Up  | Rght | Del  |
 * |------+------+------+------+------+------|       |    |  MPLY |------+------+------+------+------+------|
 * |      |      |      |      |      |      |-------|    |-------| End  | PgDn |      |      |      |      |
 * `-----------------------------------------/       /     \      \-----------------------------------------'
 *            | LGUI | LAlt | LCTR |LOWER | /Enter  /       \Space \  |RAISE | RCTR | RAlt | RGUI |
 *            |      |      |      |      |/       /         \      \ |      |      |      |      |
 *            `----------------------------------'           '------''---------------------------'
 */
[_LOWER] = LAYOUT(
  _______,   KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,                       KC_F6,   KC_F7,   KC_F8,   KC_F9,  KC_F10,  KC_F11,
  _______, _______, _______, _______, _______, _______,                       KC_HOME, KC_PGUP, _______, _______, _______, KC_F12,
  _______, _______, _______, _______, _______, _______,                       KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, _______, KC_DEL,
  _______, _______, _______, _______, _______, _______, _______,       KC_MPLY, KC_END, KC_PGDN, _______, _______, _______, _______,
                       _______, _______, _______, _______, _______,       _______, _______, _______, _______, _______
),
/* RAISE
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      |      |      |      |      |      |                    |      |      |      |      |      | TGAM |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      | Ins  | Pscr | App  |      |      |                    |      |      |      |      |      |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      | LAlt | LCtl | LShf |      | Caps |-------.    ,-------|  =   |  -   |  [   |  ]   |  \   |      |
 * |------+------+------+------+------+------|       |    |  MPLY |------+------+------+------+------+------|
 * |      | ^Z   | ^X   | ^C   | ^V   |      |-------|    |-------|  _   |  +   |  {   |  }   | Pipe |      |
 * `-----------------------------------------/       /     \      \-----------------------------------------'
 *            | LGUI | LAlt | LCTR |LOWER | /Enter  /       \Space \  |RAISE | RCTR | RAlt | RGUI |
 *            |      |      |      |      |/       /         \      \ |      |      |      |      |
 *            `----------------------------------'           '------''---------------------------'
 */
[_RAISE] = LAYOUT(
  _______, _______, _______, _______, _______, _______,                           _______,    _______,    _______,    _______,    _______,    TG(_GAMING),
  _______,  KC_INS,  KC_PSCR,   KC_APP,  KC_NO, KC_NO,                           _______,    _______,    _______,    _______,    _______,    _______,
  _______, KC_LALT,  KC_LCTL,  KC_LSFT,  KC_NO, KC_CAPS,                           KC_EQL,    KC_MINS,    KC_LBRC,    KC_RBRC,    KC_BSLS,    _______,
  _______, C(KC_Z), C(KC_X), C(KC_C), C(KC_V), KC_NO,  _______,       KC_MPLY,    S(KC_MINS),  S(KC_EQL), S(KC_LBRC), S(KC_RBRC),  S(KC_BSLS),  _______,
                        _______, _______, _______, _______, _______,       _______,   _______,    _______,    _______,    _______
),
/* GAMING
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      |      |      |      |      |      |                    |      |      |      |      |      | TGAM |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |                    |      |      |      |      |      |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |-------.    ,-------|      |      |      |      |      |      |
 * |------+------+------+------+------+------|       |    |  MPLY |------+------+------+------+------+------|
 * |      |      |      |      |      |      |-------|    |-------|      |      |      |      |      |      |
 * `-----------------------------------------/       /     \      \-----------------------------------------'
 *            |      |      | Spc  | LCTR | /       /       \       \  |      |      |      |      |
 *            |      |      |      |      |/       /         \      \ |      |      |      |      |
 *            `----------------------------------'           '------''---------------------------'
 */
[_GAMING] = LAYOUT(
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, TG(_GAMING),
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, _______,
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, _______,
  _______, _______, _______, _______, _______, _______, _______,  KC_MPLY, _______, _______, _______, _______, _______, _______,
                   _______, _______, KC_SPC, KC_LCTL, _______,     _______, _______, _______, _______, _______
),
/* EMPTY1 - Placeholder for VIA (JSON layer 4)
 */
[_EMPTY1] = LAYOUT(
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, _______,
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, _______,
  _______, _______, _______, _______, _______, _______,                     _______, _______, _______, _______, _______, _______,
  _______, _______, _______, _______, _______, _______, _______,    KC_MPLY, _______, _______, _______, _______, _______, _______,
                   _______, _______, _______, _______, _______,     _______, _______, _______, _______, _______
)
};

#ifdef ENCODER_MAP_ENABLE
// Encoder mappings for all layers
// Left encoder (index 0): Volume control
// Right encoder (index 1): Media control (previous/next track)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [_QWERTY]       = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_MPRV, KC_MNXT) },
    [_LOWER]        = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_MPRV, KC_MNXT) },
    [_RAISE]        = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_MPRV, KC_MNXT) },
    [_GAMING]       = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_MPRV, KC_MNXT) },
    [_EMPTY1]       = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_MPRV, KC_MNXT) },
};
#endif

#ifdef RGB_MATRIX_ENABLE
// Gaming overlay: keep base muted and highlight WASD as a static accent
bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (get_highest_layer(layer_state) == _GAMING) {
        // Sofle WASD positions (shifted down 1 row from Corne):
        // W: row 1, col 2
        // A: row 2, col 1
        // S: row 2, col 2
        // D: row 2, col 3
        const uint8_t coords[][2] = {
            {1, 2}, // W
            {2, 1}, // A
            {2, 2}, // S
            {2, 3}  // D
        };
        for (uint8_t i = 0; i < sizeof(coords) / sizeof(coords[0]); i++) {
            uint8_t row = coords[i][0];
            uint8_t col = coords[i][1];
            uint8_t idx = g_led_config.matrix_co[row][col];
            if (idx != NO_LED && idx >= led_min && idx < led_max) {
                rgb_matrix_set_color(idx, 0, 150, 150); // Darker teal
            }
        }
    }
    return false;
}

layer_state_t layer_state_set_user(layer_state_t state) {
    static uint8_t s_last_layer = _QWERTY;
    uint8_t current = get_highest_layer(state);
    // When leaving GAMING, clear any active modifiers more safely
    if (s_last_layer == _GAMING && current != _GAMING) {
        // Clear any held keys first to prevent ghost inputs
        clear_keyboard();
        // Small delay for USB processing
        wait_ms(10);
        // Clear modifier states
        clear_mods();
        clear_oneshot_mods();
        clear_weak_mods();
        // Final report to ensure clean state
        send_keyboard_report();
    }
    s_last_layer = current;

    switch (current) {
        case _LOWER: {
            // Lower: dark cyan/teal to combat yellow case
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(128, 255, 60);
        } break;
        case _RAISE: {
            // Raise: dark purple
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(191, 255, 100);
        } break;
        case _GAMING: {
            // Gaming: dark forest green to combat yellow case; WASD painted darker teal in indicators
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(85, 255, 50);
        } break;
        default: {
            // Base: rainbow pinwheels, slightly dimmed, slower speed
            rgb_matrix_mode_noeeprom(RGB_MATRIX_RAINBOW_PINWHEELS);
            hsv_t hsv = rgb_matrix_get_hsv();
            rgb_matrix_sethsv_noeeprom(hsv.h, 255, 80);
            rgb_matrix_set_speed_noeeprom(120);
        } break;
    }
    return state;
}
#endif

#ifdef RGB_MATRIX_ENABLE
void keyboard_post_init_user(void) {
    // Force rainbow on cold boot before any layer change or EEPROM restore
    rgb_matrix_enable_noeeprom();
    rgb_matrix_mode_noeeprom(RGB_MATRIX_RAINBOW_PINWHEELS);
    rgb_matrix_sethsv_noeeprom(175, 255, 200); // hue/sat/val; adjust to taste
    rgb_matrix_set_speed_noeeprom(120);
}
#endif

#ifdef OLED_ENABLE
#include "users/chaseddevelopment/oled/oled.h"

// Use shared userspace OLED handlers for master
oled_rotation_t oled_init_user(oled_rotation_t rotation) {
    return chased_oled_init(rotation);
}

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        chased_oled_task_master();
    } else {
        chased_oled_task_slave();
    }
    return false;
}
#endif

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // Auto-exit GAMING_FKEYS layer after pressing any F-key
    if (get_highest_layer(layer_state) == _GAMING_FKEYS) {
        if (record->event.pressed) {
            switch (keycode) {
                case KC_F1 ... KC_F12:
                    layer_off(_GAMING_FKEYS);
                    return true;
            }
        }
    }
    
    switch (keycode) {
        case KC_PRVWD:
            if (record->event.pressed) {
                if (keymap_config.swap_lctl_lgui) {
                    register_mods(mod_config(MOD_LALT));
                    register_code(KC_LEFT);
                } else {
                    register_mods(mod_config(MOD_LCTL));
                    register_code(KC_LEFT);
                }
            } else {
                if (keymap_config.swap_lctl_lgui) {
                    unregister_mods(mod_config(MOD_LALT));
                    unregister_code(KC_LEFT);
                } else {
                    unregister_mods(mod_config(MOD_LCTL));
                    unregister_code(KC_LEFT);
                }
            }
            break;
        case KC_NXTWD:
             if (record->event.pressed) {
                if (keymap_config.swap_lctl_lgui) {
                    register_mods(mod_config(MOD_LALT));
                    register_code(KC_RIGHT);
                } else {
                    register_mods(mod_config(MOD_LCTL));
                    register_code(KC_RIGHT);
                }
            } else {
                if (keymap_config.swap_lctl_lgui) {
                    unregister_mods(mod_config(MOD_LALT));
                    unregister_code(KC_RIGHT);
                } else {
                    unregister_mods(mod_config(MOD_LCTL));
                    unregister_code(KC_RIGHT);
                }
            }
            break;
        case KC_LSTRT:
            if (record->event.pressed) {
                if (keymap_config.swap_lctl_lgui) {
                     //CMD-arrow on Mac, but we have CTL and GUI swapped
                    register_mods(mod_config(MOD_LCTL));
                    register_code(KC_LEFT);
                } else {
                    register_code(KC_HOME);
                }
            } else {
                if (keymap_config.swap_lctl_lgui) {
                    unregister_mods(mod_config(MOD_LCTL));
                    unregister_code(KC_LEFT);
                } else {
                    unregister_code(KC_HOME);
                }
            }
            break;
        case KC_LEND:
            if (record->event.pressed) {
                if (keymap_config.swap_lctl_lgui) {
                    //CMD-arrow on Mac, but we have CTL and GUI swapped
                    register_mods(mod_config(MOD_LCTL));
                    register_code(KC_RIGHT);
                } else {
                    register_code(KC_END);
                }
            } else {
                if (keymap_config.swap_lctl_lgui) {
                    unregister_mods(mod_config(MOD_LCTL));
                    unregister_code(KC_RIGHT);
                } else {
                    unregister_code(KC_END);
                }
            }
            break;
        case KC_CAPS:
            // Block Caps from any source unless explicitly allowed by firmware
            if (!allow_caps_toggle_internal) {
                return false;
            }
            break;
        case KC_LCTL:
        case KC_RCTL:
            chased_oled_on_ctrl(record->event.pressed);
            break;
        case KC_LSFT:
            physical_lshift_down = record->event.pressed;
            break;
        case KC_RSFT:
            physical_rshift_down = record->event.pressed;
            break;
        case KC_SPC:
            chased_oled_on_space(record->event.pressed);
            break;
        case RGB_SOFT_OFF:
#ifdef RGB_MATRIX_ENABLE
            if (record->event.pressed) {
                hsv_t hsv = rgb_matrix_get_hsv();
                rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, 0);
            }
            return false;
#endif
    }
    return true;
}

void matrix_scan_user(void) {
    // Clear Caps once per activation to avoid rapid re-toggle loops
    bool is_on = host_keyboard_led_state().caps_lock;
    if (is_on && !caps_seen_on) {
        allow_caps_toggle_internal = true;
        tap_code(KC_CAPS);
        allow_caps_toggle_internal = false;
        caps_seen_on = true;
    } else if (!is_on) {
        caps_seen_on = false;
    }

    // Anti-stuck Shift: if Shift mod is active with no physical Shift key held, clear it after debounce
    bool shift_mod_active = (get_mods() & MOD_MASK_SHIFT) != 0;
    bool any_physical_shift = physical_lshift_down || physical_rshift_down;
    if (shift_mod_active && !any_physical_shift) {
        if (shift_stuck_since == 0) {
            shift_stuck_since = timer_read32();
        } else if (timer_elapsed32(shift_stuck_since) > 150) {
            del_mods(MOD_MASK_SHIFT);
            send_keyboard_report();
            shift_stuck_since = 0;
        }
    } else {
        shift_stuck_since = 0;
    }
}

bool led_update_user(led_t led_state) {
    // Cancel Caps immediately when host tries to enable it
    if (led_state.caps_lock && !caps_seen_on) {
        allow_caps_toggle_internal = true;
        tap_code(KC_CAPS);
        allow_caps_toggle_internal = false;
        caps_seen_on = true;
        return false; // suppress propagating Caps state
    }
    if (!led_state.caps_lock) {
        caps_seen_on = false;
    }
    return true;
}

#ifdef VIA_ENABLE
// Gracefully respond to VIA lighting queries for unsupported channels
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    (void)length;
    uint8_t *command_id = &data[0];
    uint8_t *channel_id = &data[1];

#ifndef BACKLIGHT_ENABLE
    if (*channel_id == id_qmk_backlight_channel) {
        if (*command_id == id_custom_get_value) {
            uint8_t *value_id   = &data[2];
            uint8_t *value_data = &data[3];
            switch (*value_id) {
                case id_qmk_backlight_brightness:
                case id_qmk_backlight_effect:
                    value_data[0] = 0; // report disabled/zero
                    break;
                default:
                    break;
            }
        }
        // Accept set/save as no-ops
        return;
    }
#endif

#ifndef RGBLIGHT_ENABLE
    if (*channel_id == id_qmk_rgblight_channel) {
        if (*command_id == id_custom_get_value) {
            uint8_t *value_id   = &data[2];
            uint8_t *value_data = &data[3];
            switch (*value_id) {
                case id_qmk_rgblight_brightness:
                case id_qmk_rgblight_effect:
                case id_qmk_rgblight_effect_speed:
                    value_data[0] = 0;
                    break;
                case id_qmk_rgblight_color:
                    value_data[0] = 0; // hue
                    value_data[1] = 0; // sat
                    break;
                default:
                    break;
            }
        }
        // Accept set/save as no-ops
        return;
    }
#endif

    // Not handled by keyboard-level custom handler
    *command_id = id_unhandled;
}
#endif // VIA_ENABLE

