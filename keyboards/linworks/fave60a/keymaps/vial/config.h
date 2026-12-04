#pragma once

// Vial port for Linworks FAve60A (Lx3)
// Base: keymaps/default (upstream), extended to 8 dynamic layers.

// Generated Vial keyboard UID (keep stable once released)
#define VIAL_KEYBOARD_UID {0x8B, 0x60, 0xA7, 0x1C, 0x4E, 0xD2, 0x93, 0x65}

// Unlock combo: hold ESC (0,0) + 1 (0,1) while plugging in
#define VIAL_UNLOCK_COMBO_ROWS { 0, 0 }
#define VIAL_UNLOCK_COMBO_COLS { 0, 1 }

// 8 dynamic keymap layers. The VIA line runs the QMK default of 4, so this
// line never has fewer layers than VIA.
// EEPROM: the wear-levelling (embedded flash) driver used by this keymap gives
// a 4KB logical EEPROM, so 8 * 5 * 15 * 2 = 1200B of keymaps plus every Vial
// feature table still leaves ~1.6KB for dynamic macros.
// Tap dance / combo / key override / alt repeat defaults are derived from
// TOTAL_EEPROM_BYTE_COUNT (>4000 -> 32 entries each); nothing to override.
#define DYNAMIC_KEYMAP_LAYER_COUNT 8

// Firmware version marker. keyboard.json (shared with the upstream/VIA line)
// says 1.0.0, so the Vial line carries its own version to stay distinguishable
// over USB: via line = 1.0.1, vial line = 1.1.0.
#undef DEVICE_VER
#define DEVICE_VER 0x0110

// Fixed BUILD_ID for the VIA EEPROM magic. Stock vial-qmk generates a random
// BUILD_ID per build (util/build_id.py), which invalidates the EEPROM on every
// reflash. A constant keeps user settings across firmware updates of this port.
// Bump it only if the EEPROM layout ever changes incompatibly.
#define BUILD_ID 0x60A001
