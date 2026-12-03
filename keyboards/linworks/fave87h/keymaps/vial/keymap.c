/*
Copyright 2020 <contact@vwolf.be>
Modified 2026 by NARZ (FAVE87H VIA: 4-stage RGB flags on RM_TOGG, caps indicator fixes)
This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include QMK_KEYBOARD_H

enum layers {
    _LAYER0,
    _LAYER1,
};

// Vial port shim: this QMK base predates RM_FLGN (QK_RGB_MATRIX_FLAG_NEXT).
// Define it as a custom keycode and replicate upstream rgb_matrix_flags_step()
// with the upstream default steps: all -> keylight -> underglow -> none.
#ifndef RM_FLGN
enum custom_keycodes {
    RM_FLGN = SAFE_RANGE,
};
#    define RM_FLGN_IS_CUSTOM
#endif

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

    [_LAYER0] = LAYOUT(
        KC_ESC,           KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,              KC_PSCR, KC_SCRL, KC_PAUS,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC, KC_DEL,     KC_INS,  KC_HOME, KC_PGUP,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS,             KC_DEL,  KC_END,  KC_PGDN,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT,          KC_ENT,
        KC_LSFT,          KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH,          KC_RSFT,                      KC_UP,
        KC_LCTL, KC_LGUI, KC_LALT,                            KC_SPC,                             KC_RALT, KC_RGUI, MO(1),   KC_RCTL,             KC_LEFT, KC_DOWN, KC_RGHT
    ),

    [_LAYER1] = LAYOUT(
        KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,             KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,    KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, RM_TOGG, RM_NEXT, RM_HUEU, RM_HUED, RM_SATU, RM_SATD, RM_VALU, RM_VALD, RM_FLGN, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,             KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          EE_CLR,
        KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, QK_BOOT, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS,                      KC_VOLU,
        KC_TRNS, KC_TRNS, KC_TRNS,                            KC_TRNS,                            KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,             KC_MPRV, KC_VOLD, KC_MNXT
    )
};

// RM_TOGG keycode is remapped to a 4-step flags cycle so the caps lock LED
// indicator keeps working on every step: the effect (and therefore the
// indicator hook chain) stays enabled, only rgb_matrix flags change.
//   0   = all off        ("off")
//   5   = keylights only ("upper")
//   2   = underglow only ("lower")
//   255 = everything on  ("on")
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case RM_TOGG:
            if (record->event.pressed) {
                static const uint8_t flag_steps[4] = {0, 5, 2, 255};
                uint8_t                            flags  = rgb_matrix_get_flags();
                uint8_t                            next   = 255;
                for (uint8_t i = 0; i < 4; i++) {
                    if (flag_steps[i] == flags) {
                        next = flag_steps[(i + 1) & 3];
                        break;
                    }
                }
                rgb_matrix_set_flags(next);
            }
            return false;
#ifdef RM_FLGN_IS_CUSTOM
        case RM_FLGN: {
            // Replicates upstream QMK RM_FLGN (QK_RGB_MATRIX_FLAG_NEXT):
            // forward cycle all -> keylight -> underglow -> none, and with
            // Shift held it steps in reverse. EEPROM-backed, like upstream.
            if (record->event.pressed) {
                static const uint8_t flag_steps[4] = {255, 5, 2, 0};
                uint8_t                            flags  = rgb_matrix_get_flags();
                uint8_t                            next   = 0; // unknown flags -> ALL, as upstream
                bool                               rev    = get_mods() & MOD_MASK_SHIFT;
                for (uint8_t i = 0; i < 4; i++) {
                    if (flag_steps[i] == flags) {
                        next = rev ? (i == 0 ? 3 : i - 1) : (i == 3 ? 0 : i + 1);
                        break;
                    }
                }
                rgb_matrix_set_flags(flag_steps[next]);
            }
            return false;
        }
#endif
        default:
            return true;
    }
}

bool rgb_matrix_indicators_user(void) {
    led_t host_leds = host_keyboard_led_state();
    if (host_leds.caps_lock) {
        rgb_matrix_set_color(12, 254, 189, 41); // set caps lock led color first number is index, R G B
    } else {
        rgb_matrix_set_color(12, 0, 0, 0); // turn the caps LED back off when caps lock is released
    }
    return false;
}

// Belt-and-braces: rgb_matrix_indicators_user() is only invoked on the render
// pass that ends with a flush, while this advanced hook runs on every render
// pass, so the caps lock LED turns on and off with the host state in all flag
// steps. Without the explicit "off" write the stale color survives: at flag
// steps 0 and 2 the effect renderer skips indicator LEDs entirely, so the
// previous orange stays in the buffer and the LED never goes dark.
bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (host_keyboard_led_state().caps_lock) {
        rgb_matrix_set_color(12, 254, 189, 41);
    } else {
        rgb_matrix_set_color(12, 0, 0, 0);
    }
    return false;
}
