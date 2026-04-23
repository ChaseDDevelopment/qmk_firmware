/* Copyright 2021 Dane Evans
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
// CRKBD (Corne) - Adapted from Sofle RGB
#include <stdio.h>

#include QMK_KEYBOARD_H
#include "wait.h"

#ifndef MIN
#define MIN(a,b) ((a)<(b)?(a):(b))
#endif

// RGB Matrix settings for per-key lighting
#ifdef RGB_MATRIX_ENABLE
#define RGB_MATRIX_INDICATOR_BRIGHTNESS 30

// (Removed unused RGB Matrix helper macros)
#endif

enum crkbd_layers {
    _DEFAULTS = 0,
    _QWERTY = 0,
    _LOWER,
    _RAISE,
    _GAMING,
    _NUMPAD,
};

// No multi-OS layers; single QWERTY base

// Internal guard to allow firmware to clear Caps Lock while blocking all other sources
static bool allow_caps_toggle_internal = false;
static bool caps_seen_on = false;
static bool physical_lshift_down = false;
static bool physical_rshift_down = false;
static uint32_t shift_stuck_since = 0;
static uint8_t held_shift_mod_taps = 0;

static bool is_shift_mod_tap(uint16_t keycode) {
    if (keycode < QK_MOD_TAP || keycode > QK_MOD_TAP_MAX) {
        return false;
    }

    uint8_t mods = mod_config(QK_MOD_TAP_GET_MODS(keycode));
    return (mods & MOD_MASK_SHIFT) != 0;
}

enum custom_keycodes {
    KC_PRVWD = QK_USER,
    KC_NXTWD,
    KC_LSTRT,
    KC_LEND,
    RGB_SOFT_OFF,
};

// No special OS dual-role keys

// Chordal Hold handedness map for split_3x6_3 (Corne): left half = 'L', right half = 'R'.
// With PERMISSIVE_HOLD + CHORDAL_HOLD, same-hand rolls resolve as tap (preserving letters),
// opposite-hand chords can still settle as hold when the other key is fully pressed+released.
const char chordal_hold_layout[MATRIX_ROWS][MATRIX_COLS] PROGMEM =
    LAYOUT_split_3x6_3(
        'L','L','L','L','L','L',   'R','R','R','R','R','R',
        'L','L','L','L','L','L',   'R','R','R','R','R','R',
        'L','L','L','L','L','L',   'R','R','R','R','R','R',
                    'L','L','L',   'R','R','R'
    );

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
/*
 * QWERTY (HRMs on home row; Sofle-style pinky column)
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * | Tab  |   Q  |   W  |   E  |   R  |   T  |                    |   Y  |   U  |   I  |   O  |   P  | Bspc |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | Esc  |   A  |   S  |   D  |   F  |   G  |                    |   H  |   J  |   K  |   L  |   ;  |  '   |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | LShf |   Z  |   X  |   C  |   V  |   B  |                    |   N  |   M  |   ,  |   .  |   /  | RShf |
 * `-----------------------------------------'                    `-----------------------------------------'
 *                         | LGUI | Lower| Enter|      | Space| Raise| RAlt |
 *                         `--------------------'      `--------------------'
 */
[_QWERTY] = LAYOUT_split_3x6_3(
  KC_TAB,   KC_Q,         KC_W,         KC_E,         LT(0,KC_R),   LT(0,KC_T),                   LT(0,KC_Y), LT(0,KC_U),   KC_I,         KC_O,         KC_P,            KC_BSPC,
  KC_ESC,   LGUI_T(KC_A), LALT_T(KC_S), LSFT_T(KC_D), LCTL_T(KC_F), LT(0,KC_G),                   LT(0,KC_H), RCTL_T(KC_J), RSFT_T(KC_K), RALT_T(KC_L), RGUI_T(KC_SCLN), KC_QUOT,
  KC_LSFT,  KC_Z,         KC_X,         KC_C,         KC_V,         LT(0,KC_B),                   LT(0,KC_N), KC_M,         KC_COMM,      KC_DOT,       KC_SLSH,         KC_RSFT,
                                       KC_LGUI,      MO(_LOWER),   KC_ENT,      KC_SPC,      MO(_RAISE),         KC_LCTL
),

/*
 * LOWER (Numbers + F-keys + Sofle-style navigation)
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      |   1  |   2  |   3  |   4  |   5  |                    |   6  |   7  |   8  |   9  |   0  | F11  |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |  F1  |  F2  |  F3  |  F4  |  F5  |                    | Left | Down |  Up  | Right|      | F12  |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |  F6  |  F7  |  F8  |  F9  | F10  |                    | End  | PgDn | Home | PgUp |      | Del  |
 * `-----------------------------------------'                    `-----------------------------------------'
 *                         |      |      | Enter|      | Space|      |      |
 *                         `--------------------'      `--------------------'
 */
[_LOWER] = LAYOUT_split_3x6_3(
  KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,                     KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_F11,
  _______,  KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,                    KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, _______, KC_F12,
  _______,  KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,                   KC_HOME,  KC_END, KC_PGDN, KC_PGUP, _______, KC_DEL,
                             _______, _______,     _______,      _______, _______,     _______
),

/*
 * RAISE (Sofle-faithful: symbols, mods, Ctrl-combos)
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      | Ins  | PScr | App  |      |      |                    |      |      |      |      |      |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      | LAlt | LCtl | LShf |      | Caps |                    |   =  |   -  |   [  |   ]  |   \  |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |  ^Z  |  ^X  |  ^C  |  ^V  |      |                    |   _  |   +  |   {  |   }  |   |  | Num  |
 * `-----------------------------------------'                    `-----------------------------------------'
 *                         |      | Game | Enter|      | Space|      |      |
 *                         `--------------------'      `--------------------'
 */
[_RAISE] = LAYOUT_split_3x6_3(
  KC_GRV,  KC_INS,  KC_PSCR, KC_APP,  KC_NO,   KC_NO,                     _______,    _______,    _______,    _______,    _______,    TG(_GAMING),
  _______,  KC_LALT, KC_LCTL, KC_LSFT, KC_NO,   KC_CAPS,                   KC_EQL,     KC_MINS,    KC_LBRC,    KC_RBRC,    KC_BSLS,    _______,
  _______,  C(KC_Z), C(KC_X), C(KC_C), C(KC_V), KC_NO,                     S(KC_MINS), S(KC_EQL),  S(KC_LBRC), S(KC_RBRC), S(KC_BSLS), TG(_NUMPAD),
                             _______, _______, _______,      _______, _______,     _______
),

/*
 * GAMING (toggle on/off via RAISE + Game thumb)
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * | Esc  |   Q  |   W  |   E  |   R  |   T  |                    |      |      |      |      |      |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | Tab  |   A  |   S  |   D  |   F  |   G  |                    |      |      |      |      |      |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * | LShf |   Z  |   X  |   C  |   V  |   B  |                    |      |      |      |      |      |      |
 * `-----------------------------------------'                    `-----------------------------------------'
 *                         | LAlt | Space| LCtl |      | LAlt | EXIT | Enter|
 *                         `--------------------'      `--------------------'
 */
[_GAMING] = LAYOUT_split_3x6_3(
  KC_TAB,   KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,                     KC_P,    KC_O,    KC_I,    KC_U,    KC_T,    KC_BSPC,
  KC_ESC,   KC_A,    KC_S,    KC_D,    KC_F,    KC_G,                     KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT,
  KC_LSFT,  KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,                     KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT,
                             KC_SPC, KC_LCTL,      KC_ENT,     KC_SPC, _______, TG(_GAMING)
),

/*
 * NUMPAD (toggle from RAISE; top-right exits; middle right thumb is 0)
 * ,-----------------------------------------.                    ,-----------------------------------------.
 * |      |      |      |      |      |      |                    |   7  |   8  |   9  |   /  |   *  | Exit |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |                    |   4  |   5  |   6  |   -  |   +  |      |
 * |------+------+------+------+------+------|                    |------+------+------+------+------+------|
 * |      |      |      |      |      |      |                    |   1  |   2  |   3  |      |   .  | Enter|
 * `-----------------------------------------'                    `-----------------------------------------'
 *                         |      |      |      |      |      |   0  |
 *                         `--------------------'      `--------------------'
 */
[_NUMPAD] = LAYOUT_split_3x6_3(
  _______, _______, _______, _______, _______, _______,                  KC_7,   KC_8,   KC_9,    KC_SLSH, KC_ASTR, TG(_NUMPAD),
  _______, _______, _______, _______, _______, _______,                  KC_4,   KC_5,   KC_6,    KC_MINS, KC_PLUS, _______,
  _______, _______, _______, _______, _______, _______,                  KC_1,   KC_2,   KC_3,    _______, KC_DOT,  KC_ENT,
                           _______, _______, _______,          _______, _______, KC_0
),
};

#ifdef RGB_MATRIX_ENABLE
// Restore per-layer lighting so each layer has a distinct look in firmware.
// You can use VIA to experiment on a given layer, then we can bake those
// choices below. VIA changes will be overridden on layer change.

// Gaming overlay: keep base muted and highlight WASD as a static accent
bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (get_highest_layer(layer_state) == _GAMING) {
        const uint8_t coords[][2] = {
            {0, 2}, // W (row 0, col 2)
            {1, 1}, // A (row 1, col 1)
            {1, 2}, // S (row 1, col 2)
            {1, 3}  // D (row 1, col 3)
        };
        for (uint8_t i = 0; i < sizeof(coords) / sizeof(coords[0]); i++) {
            uint8_t row = coords[i][0];
            uint8_t col = coords[i][1];
            uint8_t idx = g_led_config.matrix_co[row][col];
            if (idx != NO_LED && idx >= led_min && idx < led_max) {
                rgb_matrix_set_color(idx, 255, 0, 0);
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
            // Lower: static cyan, reduced brightness
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(HSV_CYAN);
            hsv_t hsv = rgb_matrix_get_hsv();
            rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, 80);
        } break;
        case _RAISE: {
            // Raise: static purple, reduced brightness
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(HSV_PURPLE);
            hsv_t hsv = rgb_matrix_get_hsv();
            rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, 80);
        } break;
        case _GAMING: {
            // Gaming: static gold base (muted); WASD painted red in indicators
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(HSV_GOLD);
            hsv_t hsv = rgb_matrix_get_hsv();
            rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, 60);
        } break;
        case _NUMPAD: {
            // Numpad: static green, reduced brightness
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(HSV_GREEN);
            hsv_t hsv = rgb_matrix_get_hsv();
            rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, 80);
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

// Use shared userspace OLED handlers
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
    if (is_shift_mod_tap(keycode)) {
        if (record->event.pressed) {
            held_shift_mod_taps++;
        } else if (held_shift_mod_taps > 0) {
            held_shift_mod_taps--;
        }
    }

    switch (keycode) {
        // Symbol-hold: tap = letter, hold = shifted symbol. Timing (TAPPING_TERM,
        // FLOW_TAP_TERM, CHORDAL_HOLD, PERMISSIVE_HOLD) is shared with HRMs via
        // QMK's action_tapping state machine. See docs/mod_tap.md "Intercepting Mod-Taps".
        case LT(0, KC_R):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_9));     return false; }
            return true;
        case LT(0, KC_T):
            if (!record->tap.count && record->event.pressed) { tap_code16(KC_LBRC);     return false; }
            return true;
        case LT(0, KC_Y):
            if (!record->tap.count && record->event.pressed) { tap_code16(KC_RBRC);     return false; }
            return true;
        case LT(0, KC_U):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_0));     return false; }
            return true;
        case LT(0, KC_G):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_LBRC));  return false; }
            return true;
        case LT(0, KC_H):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_RBRC));  return false; }
            return true;
        case LT(0, KC_B):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_COMM));  return false; }
            return true;
        case LT(0, KC_N):
            if (!record->tap.count && record->event.pressed) { tap_code16(S(KC_DOT));   return false; }
            return true;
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

    // Copy/paste OLED feedback removed; handled by userspace if desired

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
    bool any_shift_source = physical_lshift_down || physical_rshift_down || held_shift_mod_taps > 0;
    if (shift_mod_active && !any_shift_source) {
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

    // No OS dual-role handling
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


