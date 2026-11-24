#pragma once

// Generated UID for Neo Ergo Tri-mode Vial port (keep stable once released)
#define VIAL_KEYBOARD_UID {0xD4, 0x6A, 0x1F, 0x83, 0xB2, 0x5C, 0x90, 0x7E}

// Unlock combo: hold ESC (matrix 0,0) + '1' (matrix 0,1) while plugging in
#define VIAL_UNLOCK_COMBO_ROWS { 0, 0 }
#define VIAL_UNLOCK_COMBO_COLS { 0, 1 }

#define DYNAMIC_KEYMAP_LAYER_COUNT 16
#define DYNAMIC_KEYMAP_MACRO_COUNT 64
#define VIAL_TAP_DANCE_ENTRIES 64
#define VIAL_COMBO_ENTRIES 64
#define VIAL_KEY_OVERRIDE_ENTRIES 32

// VialRGB is enabled in rules.mk (VIALRGB_ENABLE = yes) so vialrgb.c is
// compiled and -DVIALRGB_ENABLE is passed once on the command line.
// Do NOT also #define it here (duplicate-macro warning under -Werror).
// Neo Ergo has only ~16 LEDs - per-key Direct Control is impractical.
// Exclude it from VIALRGB_GET_SUPPORTED so VialRZ hides the Direct Control effect.
#define VIALRGB_NO_DIRECT
