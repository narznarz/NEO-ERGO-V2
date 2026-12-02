// Copyright 2025 emolitor (github.com/emolitor)
// Copyright 2024 Westberry Technology (ChangZhou) Corp., Ltd
// SPDX-License-Identifier: GPL-2.0-or-later*/

#include QMK_KEYBOARD_H
#include "wireless.h"
#include "qmk_settings.h"

#ifdef MEASURE_BUILD
#    include "send_string.h"
#    include "printf.h"

// v2.50m4 measurement build (not compiled in normal builds).
enum {
    M_PRE = 0,
    M_KB,
    M_PST,
    M_HID,
    M_DEF,
    M_HK,
    M_MTX,
    M_MSCAN,
    M_ACT,
    M_QTM,
    M_RBT,
    M_TAIL,
    M_WIRE,
    M_WL,
    M_CON,
    M_COUNT
};

static uint32_t m_scan_last, m_scan_cnt, m_scan_max;
static uint32_t m_rgb_last, m_rgb_max;
static uint32_t m_post_cnt, m_post_sum, m_post_max;
static uint32_t m_freeze_cnt, m_freeze_sum, m_freeze_max;
static uint32_t m_idle_cnt, m_idle_sum, m_idle_max;
static uint32_t m_nkro_cnt, m_nkro_sum, m_nkro_max;
static uint32_t m_dur_max[M_COUNT];
static uint32_t m_dur_cnt[M_COUNT];
static bool     m_suppress_iter = false;
static void     measure_dump(void);
void            measure_house_hook(uint32_t d);
void            measure_rec(uint8_t id, uint32_t d);
void            measure_end_iter(void);
#endif

/* v2.43 layer-indicator palette. quantum/color.h defines same-named macros
 * with different values, so #undef them first. */
#undef RGB_GOLD
#undef RGB_CYAN
#undef RGB_PINK
#define RGB_GOLD  0xFF, 0x72, 0x00
#define RGB_CYAN  0x00, 0xF6, 0xFF
#define RGB_PINK  0xFF, 0x00, 0x30

// USB wired mode: fade out LEDs after idle timeout, keep MCU awake.
// RGB SLEEP TIMER: wired idle seconds before fade-out, web-controlled (valueId 6).
#define USB_LED_IDLE_WIRED_DEFAULT_SEC    600   // 10min
#define USB_LED_IDLE_WIRELESS_DEFAULT_SEC 120   // 2min (original LPWR timeout)
#define USB_LED_FADE_MS          3000

// Wireless sleep: fade LEDs out before MCU enters STOP mode (2min LPWR timeout).
static bool     wls_sleep_fade_active = false;
static uint32_t wls_sleep_fade_start = 0;

enum usb_led_phase_t {
    USB_LED_ACTIVE = 0,
    USB_LED_FADING_OUT,
    USB_LED_OFF,
    USB_LED_FADING_IN,
};

static uint32_t          usb_led_idle_timer = 0;
static uint32_t          usb_led_fade_timer = 0;
static enum usb_led_phase_t usb_led_phase   = USB_LED_ACTIVE;
static uint8_t           usb_led_saved_v    = 0xFF;
static uint8_t           usb_led_fade_from  = 0xFF;
static uint8_t           usb_led_fade_to    = 0xFF;

// Boot LED fade-in: 0 -> saved brightness V over 3s on power-on.
static bool     boot_fade_pending = true;
static bool     boot_fade_active  = false;
static uint32_t boot_fade_start   = 0;
static uint8_t  boot_fade_target  = 0;

// RGB speed 0: freeze animation frame (stop rendering changes) and keep the
// exact displayed LED colors. The last flushed/displayed frame is captured as
// per-LED RGB and persisted in user datablock EEPROM so it survives
// reboot/reconnect. While frozen, hue/sat/val/mode changes are reflected
// immediately by re-rendering and re-capturing the frame.
#include <string.h>
#include "ws2812.h"

extern uint32_t g_rgb_timer;
extern ws2812_led_t ws2812_leds[WS2812_LED_COUNT];

#define RGB_FREEZE_LED_COUNT RGB_MATRIX_LED_COUNT

typedef struct {
    uint8_t magic;  // 0xA5 = valid frozen frame
    uint8_t mode;
    uint8_t h;
    uint8_t s;
    uint8_t v;
    uint8_t r[RGB_FREEZE_LED_COUNT];
    uint8_t g[RGB_FREEZE_LED_COUNT];
    uint8_t b[RGB_FREEZE_LED_COUNT];
} rgb_freeze_store_t;

enum {
    RGB_FREEZE_MAGIC = 0xA5,
};

static bool     rgb_frozen                 = false;
static bool     rgb_freeze_restore_pending = true;
static bool     rgb_freeze_has_snapshot    = false;
static bool     rgb_freeze_needs_recapture = false;
static bool     rgb_freeze_capture_ready   = false;
static bool     rgb_freeze_capture_shadow  = false;
static bool     rgb_freeze_save_pending    = false;
static uint32_t g_rgb_timer_saved          = 0;
static uint8_t  rgb_frozen_mode            = 0;
static uint8_t  rgb_frozen_h               = 0;
static uint8_t  rgb_frozen_s               = 0;
static uint8_t  rgb_frozen_v               = 0;
static uint8_t  rgb_frozen_r[RGB_FREEZE_LED_COUNT];
static uint8_t  rgb_frozen_g[RGB_FREEZE_LED_COUNT];
static uint8_t  rgb_frozen_b[RGB_FREEZE_LED_COUNT];
static uint8_t  rgb_shadow_r[RGB_FREEZE_LED_COUNT];
static uint8_t  rgb_shadow_g[RGB_FREEZE_LED_COUNT];
static uint8_t  rgb_shadow_b[RGB_FREEZE_LED_COUNT];
static bool     rgb_shadow_valid           = false;

static void rgb_freeze_capture_from_ws2812(void) {
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        rgb_frozen_r[i] = ws2812_leds[i].r;
        rgb_frozen_g[i] = ws2812_leds[i].g;
        rgb_frozen_b[i] = ws2812_leds[i].b;
    }
    hsv_t hsv       = rgb_matrix_get_hsv();
    rgb_frozen_mode = rgb_matrix_get_mode();
    rgb_frozen_h    = hsv.h;
    rgb_frozen_s    = hsv.s;
    rgb_frozen_v    = hsv.v;
    rgb_freeze_has_snapshot    = true;
    rgb_freeze_needs_recapture = false;
    rgb_freeze_capture_ready   = false;
    rgb_freeze_capture_shadow  = false;
}

static void rgb_freeze_capture_from_shadow(void) {
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        rgb_frozen_r[i] = rgb_shadow_r[i];
        rgb_frozen_g[i] = rgb_shadow_g[i];
        rgb_frozen_b[i] = rgb_shadow_b[i];
    }
    hsv_t hsv       = rgb_matrix_get_hsv();
    rgb_frozen_mode = rgb_matrix_get_mode();
    rgb_frozen_h    = hsv.h;
    rgb_frozen_s    = hsv.s;
    rgb_frozen_v    = hsv.v;
    rgb_freeze_has_snapshot    = true;
    rgb_freeze_needs_recapture = false;
    rgb_freeze_capture_ready   = false;
    rgb_freeze_capture_shadow  = false;
}

static void rgb_freeze_update_shadow(void) {
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        rgb_shadow_r[i] = ws2812_leds[i].r;
        rgb_shadow_g[i] = ws2812_leds[i].g;
        rgb_shadow_b[i] = ws2812_leds[i].b;
    }
    rgb_shadow_valid = true;
}

static void rgb_freeze_save_eeprom(void) {
    rgb_freeze_store_t store = {0};
    store.magic = RGB_FREEZE_MAGIC;
    store.mode  = rgb_frozen_mode;
    store.h     = rgb_frozen_h;
    store.s     = rgb_frozen_s;
    store.v     = rgb_frozen_v;
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        store.r[i] = rgb_frozen_r[i];
        store.g[i] = rgb_frozen_g[i];
        store.b[i] = rgb_frozen_b[i];
    }
    eeconfig_update_user_datablock(&store, 0, sizeof(store));
}

static bool rgb_freeze_load_eeprom(void) {
    rgb_freeze_store_t store = {0};
    eeconfig_read_user_datablock(&store, 0, sizeof(store));
    if (store.magic != RGB_FREEZE_MAGIC) {
        return false;
    }
    bool all_off = true;
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        if (store.r[i] || store.g[i] || store.b[i]) {
            all_off = false;
            break;
        }
    }
    if (all_off) {
        return false;
    }
    // Reject an all-off (or all-zero) snapshot: after a battery power-cycle a
    // stale/blank frame would overwrite the live render and look like the LEDs
    // are dead. Only restore a frame that actually has lit pixels.
    bool any_lit = false;
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        if (store.r[i] || store.g[i] || store.b[i]) {
            any_lit = true;
            break;
        }
    }
    if (!any_lit) {
        return false;
    }
    rgb_frozen_mode = store.mode;
    rgb_frozen_h    = store.h;
    rgb_frozen_s    = store.s;
    rgb_frozen_v    = store.v;
    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        rgb_frozen_r[i] = store.r[i];
        rgb_frozen_g[i] = store.g[i];
        rgb_frozen_b[i] = store.b[i];
    }
    return true;
}

static void rgb_freeze_apply_snapshot(void) {
    if (!rgb_frozen || !rgb_freeze_has_snapshot || rgb_freeze_needs_recapture) {
        return;
    }
    // Reapply the frozen frame every render so the animation stays fixed.
    // If only brightness (v) changed (including fades), scale the stored frame.
    hsv_t hsv = rgb_matrix_get_hsv();
    if (rgb_matrix_get_mode() == rgb_frozen_mode && hsv.h == rgb_frozen_h && hsv.s == rgb_frozen_s && hsv.v != rgb_frozen_v) {
        uint16_t base_v = rgb_frozen_v ? rgb_frozen_v : 1;
        for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
            uint8_t r = (uint8_t)(((uint16_t)rgb_frozen_r[i] * hsv.v) / base_v);
            uint8_t g = (uint8_t)(((uint16_t)rgb_frozen_g[i] * hsv.v) / base_v);
            uint8_t b = (uint8_t)(((uint16_t)rgb_frozen_b[i] * hsv.v) / base_v);
            rgb_matrix_set_color(i, r, g, b);
        }
        return;
    }

    for (uint8_t i = 0; i < RGB_FREEZE_LED_COUNT; i++) {
        rgb_matrix_set_color(i, rgb_frozen_r[i], rgb_frozen_g[i], rgb_frozen_b[i]);
    }
}

void eeconfig_init_user_datablock(void) {
    rgb_freeze_store_t store = {0};
    store.magic = 0x00;
    eeconfig_update_user_datablock(&store, 0, sizeof(store));
}

static void rgb_freeze_task(bool allow_capture) {
    uint8_t speed = rgb_matrix_get_speed();

    if (speed != 0) {
        if (rgb_frozen) {
            // Resume animation from the saved phase.
            g_rgb_timer = g_rgb_timer_saved;
        }
        rgb_frozen                 = false;
        rgb_freeze_has_snapshot    = false;
        rgb_freeze_needs_recapture = false;
        rgb_freeze_capture_ready   = false;
        rgb_freeze_capture_shadow  = false;
        rgb_freeze_save_pending    = false;
        rgb_freeze_restore_pending = false;
        if (allow_capture) {
            rgb_freeze_update_shadow();
        }
        return;
    }

    if (!rgb_frozen) {
        g_rgb_timer_saved = g_rgb_timer;
        if (rgb_freeze_restore_pending) {
            // Boot/reconnect: restore the persisted frozen frame ONLY if it is
            // valid (rgb_freeze_load_eeprom rejects all-off/blank frames).
            // A stale/all-off snapshot would overwrite live render and look dead.
            rgb_freeze_has_snapshot    = rgb_freeze_load_eeprom();
            rgb_freeze_restore_pending = false;
            rgb_freeze_needs_recapture = !rgb_freeze_has_snapshot;
            rgb_freeze_capture_ready   = false;
            rgb_freeze_capture_shadow  = false;
            rgb_freeze_save_pending    = false;
        } else {
            // Freeze at the actually displayed frame (last frame before stop).
            if (rgb_shadow_valid) {
                rgb_freeze_capture_from_shadow();
            } else {
                rgb_freeze_capture_from_ws2812();
            }
            rgb_freeze_save_pending = true;
            if (allow_capture) {
                rgb_freeze_save_eeprom();
                rgb_freeze_save_pending = false;
            }
        }
        rgb_frozen = true;
    }

    // Keep raw timer stable; also preserves timer-based phase continuity.
    g_rgb_timer = g_rgb_timer_saved;

    if (allow_capture && rgb_freeze_save_pending && rgb_freeze_has_snapshot && !rgb_freeze_needs_recapture) {
        rgb_freeze_save_eeprom();
        rgb_freeze_save_pending = false;
    }

    if (rgb_freeze_needs_recapture) {
        if (allow_capture && rgb_freeze_capture_ready) {
            // Capture freshly rendered frame with new settings.
            rgb_freeze_capture_from_ws2812();
            rgb_freeze_save_eeprom();
        } else if (allow_capture) {
            rgb_freeze_capture_ready = true;
        }
        return;
    }

    // Setting change while frozen: reflect immediately.
    // - hue/sat/mode change: re-render and recapture a new frozen frame.
    // - brightness (v) change: keep snapshot and scale on apply (no recapture).
    if (rgb_freeze_has_snapshot) {
        hsv_t   hsv  = rgb_matrix_get_hsv();
        uint8_t mode = rgb_matrix_get_mode();
        if (mode != rgb_frozen_mode || hsv.h != rgb_frozen_h || hsv.s != rgb_frozen_s) {
            rgb_frozen_mode            = mode;
            rgb_frozen_h               = hsv.h;
            rgb_frozen_s               = hsv.s;
            rgb_frozen_v               = hsv.v;
            rgb_freeze_has_snapshot    = false;
            rgb_freeze_needs_recapture = true;
            rgb_freeze_capture_ready   = false; // need a render pass with new settings
            rgb_freeze_capture_shadow  = false;
        }
    } else if (allow_capture) {
        rgb_freeze_capture_from_ws2812();
        rgb_freeze_save_eeprom();
    }
}

static uint8_t usb_led_scale255(void) {
    if (usb_led_phase == USB_LED_ACTIVE) return 255;
    if (usb_led_phase == USB_LED_OFF) return 0;

    uint32_t elapsed = timer_elapsed32(usb_led_fade_timer);
    if (elapsed >= USB_LED_FADE_MS) {
        return usb_led_fade_to;
    }

    if (usb_led_fade_to >= usb_led_fade_from) {
        return (uint8_t)(usb_led_fade_from + ((uint32_t)(usb_led_fade_to - usb_led_fade_from) * elapsed) / USB_LED_FADE_MS);
    } else {
        return (uint8_t)(usb_led_fade_from - ((uint32_t)(usb_led_fade_from - usb_led_fade_to) * elapsed) / USB_LED_FADE_MS);
    }
}

static void usb_led_apply_val(uint8_t v) {
    hsv_t hsv = rgb_matrix_get_hsv();
    rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, v);
}

static void usb_led_idle_wake(void) {
    // Clear any sleep-fade state so a key press fully restores LEDs and the
    // RGB SLEEP TIMER can trigger again after the next idle period.
    wls_sleep_fade_active = false;
    // A zero target brightness would fade 0 -> 0 and leave the LEDs dark
    // (same failure mode as battery cold-boot). Fall back to saved/max.
    if (usb_led_saved_v == 0) {
        uint8_t cur_v = rgb_matrix_get_hsv().v;
        usb_led_saved_v = cur_v ? cur_v : RGB_MATRIX_MAXIMUM_BRIGHTNESS;
    }
    if (usb_led_phase == USB_LED_OFF) {
        gpio_write_pin_low(LED_POWER_EN_PIN);
        // 즉시 밝기 복구 (원본 VIA와 동일): 페이드 대기 없이 바로 점등
        if (usb_led_saved_v == 0) {
            usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
        }
        usb_led_apply_val(usb_led_saved_v);
        usb_led_phase      = USB_LED_ACTIVE;
        usb_led_idle_timer = timer_read32();
    } else if (usb_led_phase == USB_LED_FADING_OUT) {
        uint8_t cur = usb_led_scale255();
        usb_led_phase      = USB_LED_FADING_IN;
        usb_led_fade_timer = timer_read32();
        usb_led_fade_from  = cur;
        usb_led_fade_to    = usb_led_saved_v;
        usb_led_apply_val(cur);
    }
    usb_led_idle_timer = timer_read32();
}

typedef union {
    uint32_t raw;
    struct __attribute__((packed)) {
        uint8_t  flag       : 1;
        uint8_t  devs       : 3;
        uint8_t  top_grp    : 1;  // 1=ON
        uint8_t  side_grp   : 1;  // 1=ON
        uint8_t  inner_grp  : 1;  // 1=ON
        uint8_t  mono_grp   : 1;  // 1=all colors -> warm white
        uint16_t rgb_sleep_wired    : 12;  // wired idle seconds (valueId 6)
        uint16_t rgb_sleep_wireless : 12;  // wireless idle seconds (valueId 7)
    };
} confinfo_t;
_Static_assert(sizeof(confinfo_t) == 4, "confinfo_t must be 32-bit");
confinfo_t confinfo;

/* v2.43: keyboard-level feature flags, persisted in the new 1-byte kb datablock.
 * NOTE: confinfo_t is 32 bits and must not grow; the new bits live here. */
typedef union {
    uint8_t raw;
    struct __attribute__((packed)) {
        uint8_t layer_indicator_toggle : 1;  // layer indicator on/off state
        uint8_t mini_led_caps          : 1;  // show Caps Lock on side LEDs option
        uint8_t reserved               : 6;
    };
} kb_flags_t;

static kb_flags_t kb_flags;

#if (EECONFIG_KB_DATA_SIZE) > 0
/* v2.43: confinfo lives in kb datablock bytes 0..3, toggle flags in byte 4.
 * Use the datablock API directly (no shims — the stock eeconfig_read_kb()/
 * eeconfig_update_kb() compile out when EECONFIG_KB_DATA_SIZE > 0). */
#endif

/* KC_LAYER_LED_SHOW hold flag (active while the key is held) */
static bool layer_ind_mom_active = false;

uint32_t post_init_timer = 0x00;

uint8_t blink_index  = 0;
bool    blink_fast   = true;
bool    blink_slow   = true;

// Implement a circular linked list of devices to support FN+TAB device
// selection
struct devs_list {
    int               devs;
    struct devs_list *next;
};

// Stock firmware cycles only three modes: USB -> BT -> 2.4G -> USB.
// BT1 is used as the representative Bluetooth device for the cycle;
// individual BT1/2/3 selection is done by long-pressing the dedicated keys.
struct devs_list devs[] = {
    {.devs = DEVS_USB, .next = &devs[1]},
    {.devs = DEVS_BT1, .next = &devs[2]},
    {.devs = DEVS_2G4, .next = &devs[0]}
};

struct devs_list *current_dev = &devs[0]; // Default circular linked list to USB device

// Hack
void md_send_devinfo(const char *name);

// We use per-key tapping term to allow the wireless keys to have a much
// longer tapping term, therefore a longer hold, to match the default
// firmware behaviour.
uint16_t get_tapping_term_kb(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    switch (keycode) {
        case LT(0, KC_BT_HOST1):
        case LT(0, KC_BT_HOST2):
        case LT(0, KC_BT_HOST3):
        case LT(0, KC_BT_2_4G):
        case KC_BT_HOST1:
        case KC_BT_HOST2:
        case KC_BT_HOST3:
        case KC_BT_2_4G:
            return WIRELESS_TAPPING_TERM;
        default:
            return 0;  // vial-qmk: 0 means use default tapping term
    }
}

// Tap/hold state for VIA custom wireless keycodes (KC_BT_HOST1/2/3, KC_BT_2_4G).
// Tap = select device, hold (WIRELESS_TAPPING_TERM) = enter pairing.
static uint16_t via_wireless_timer;
static uint16_t via_wireless_keycode;
static bool     via_wireless_hold_fired;

void keyboard_post_init_kb(void) {
    eeconfig_read_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
    eeconfig_read_kb_datablock(&kb_flags.raw, 4, sizeof(kb_flags.raw));  // v2.43: toggle states in kb datablock byte 0
    if (!confinfo.raw) {
        confinfo.flag       = true;
        confinfo.devs       = DEVS_USB;
        confinfo.top_grp    = 1;
        confinfo.side_grp   = 1;
        confinfo.inner_grp  = 1;
        confinfo.mono_grp   = 0;
        confinfo.rgb_sleep_wired    = USB_LED_IDLE_WIRED_DEFAULT_SEC;
        confinfo.rgb_sleep_wireless = USB_LED_IDLE_WIRELESS_DEFAULT_SEC;
        eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
    } else {
        // Existing EEPROM from before the split timers existed reads 0 -> defaults.
        if (confinfo.rgb_sleep_wired == 0) {
            confinfo.rgb_sleep_wired = USB_LED_IDLE_WIRED_DEFAULT_SEC;
            eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
        }
        if (confinfo.rgb_sleep_wireless == 0) {
            confinfo.rgb_sleep_wireless = USB_LED_IDLE_WIRELESS_DEFAULT_SEC;
            eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
        }
        // New toggle bits default to ON when upgrading from older firmware
        // (raw != 0 but bits may be 0). Force-on if never set? Heuristic:
        // if both are 0 and this is an old config, treat as ON. However we
        // cannot perfectly detect; keep explicit: ensure at least initialized
        // by checking a sentinel not available. To be safe, if user stored
        // values they remain; default-ON is handled by raw==0 path only.
        // For upgrades, we keep them as-is (possibly 0) — acceptable.
    }

    gpio_write_pin_low(LED_POWER_EN_PIN);
    gpio_set_pin_output_open_drain(LED_POWER_EN_PIN);

    //gpio_set_pin_output(ESCAPE_PIN);
    //gpio_set_pin_output(DEVS_BT1_PIN);
    //gpio_set_pin_output(DEVS_BT2_PIN);
    //gpio_set_pin_output(DEVS_BT3_PIN);
    //gpio_set_pin_output(DEVS_2G4_PIN);

    // Set GPIO as high input for battery charging state
    // gpio_set_pin_input(BT_CABLE_PIN);
    // gpio_set_pin_input_high(BT_CHARGE_PIN);

    // Set USB_POWER_EN_PIN state before enabling the output to avoid instability
    if (confinfo.devs == DEVS_USB && gpio_read_pin(BT_CABLE_PIN)) {
        gpio_write_pin_low(USB_POWER_EN_PIN);
    } else {
        gpio_write_pin_high(USB_POWER_EN_PIN);
    }
    gpio_set_pin_output(USB_POWER_EN_PIN);

    wireless_init();
    md_send_devinfo(MD_BT_NAME);
    wait_ms(10);
    wireless_devs_change(!confinfo.devs, confinfo.devs, false);
    post_init_timer         = timer_read32();
    usb_led_idle_timer      = timer_read32();
    usb_led_phase           = USB_LED_ACTIVE;

    keyboard_post_init_user();
}

void usb_power_connect(void) {
    gpio_write_pin_low(USB_POWER_EN_PIN);
}

void usb_power_disconnect(void) {
    gpio_write_pin_high(USB_POWER_EN_PIN);
}

void suspend_power_down_kb(void) {
    gpio_write_pin_high(LED_POWER_EN_PIN);

    suspend_power_down_user();
}

void suspend_wakeup_init_kb(void) {
    gpio_write_pin_low(LED_POWER_EN_PIN);
    // Restore brightness after the wireless sleep fade-out with a smooth 3s fade-in.
    wls_sleep_fade_active = false;
    if (wireless_get_current_devs() != DEVS_USB) {
        uint8_t restore_v = usb_led_saved_v ? usb_led_saved_v : rgb_matrix_get_hsv().v;
        if (restore_v == 0) {
            restore_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
        }
        usb_led_saved_v    = restore_v;
        usb_led_phase      = USB_LED_FADING_IN;
        usb_led_fade_timer = timer_read32();
        usb_led_fade_from  = 0;
        usb_led_fade_to    = restore_v;
        usb_led_apply_val(0);
    } else {
        // Wired resume: LED-OFF faded V down to 0, so restore it here.
        // Without this the LEDs stay dark after PC sleep/wake.
        wls_sleep_fade_active = false;
        uint8_t restore_v = usb_led_saved_v ? usb_led_saved_v : rgb_matrix_get_hsv().v;
        if (restore_v == 0) {
            restore_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
        }
        usb_led_saved_v    = restore_v;
        usb_led_phase      = USB_LED_FADING_IN;
        usb_led_fade_timer = timer_read32();
        usb_led_fade_from  = 0;
        usb_led_fade_to    = restore_v;
        usb_led_apply_val(0);
    }
    usb_led_idle_timer = timer_read32();

    wireless_devs_change(wireless_get_current_devs(), wireless_get_current_devs(), false);
    suspend_wakeup_init_user();
}

bool lpwr_is_allow_timeout_hook(void) {
    if (wireless_get_current_devs() == DEVS_USB) {
        return false;
    }

    return true;
}

void usb_led_idle_task(void);

void wireless_post_task(void) {
#ifdef MEASURE_BUILD
    uint32_t m_t_post = timer_read32();
    uint32_t m_t0     = m_t_post;
#endif
    rgb_freeze_task(true);
#ifdef MEASURE_BUILD
    {
        uint32_t d = timer_read32() - m_t0;
        m_freeze_cnt++;
        m_freeze_sum += d;
        if (d > m_freeze_max) m_freeze_max = d;
        m_t0 = timer_read32();
    }
#endif

    if (post_init_timer && timer_elapsed32(post_init_timer) >= 100) {
        md_send_devctrl(MD_SND_CMD_DEVCTRL_FW_VERSION);   // get the module fw version.
        md_send_devctrl(MD_SND_CMD_DEVCTRL_SLEEP_BT_EN);  // timeout 30min to sleep in bt mode, enable
        md_send_devctrl(MD_SND_CMD_DEVCTRL_SLEEP_2G4_EN); // timeout 30min to sleep in 2.4g mode, enable
        wireless_devs_change(!confinfo.devs, confinfo.devs, false);
        post_init_timer = 0x00;
    }

    // Fire hold action for VIA custom wireless keycodes once term is exceeded.
    if (via_wireless_keycode && !via_wireless_hold_fired &&
        timer_elapsed(via_wireless_timer) >= WIRELESS_TAPPING_TERM) {
        if (*md_getp_state() != MD_STATE_PAIRING) {
            uint8_t devs = (via_wireless_keycode == KC_BT_HOST1)   ? DEVS_BT1
                           : (via_wireless_keycode == KC_BT_HOST2) ? DEVS_BT2
                           : (via_wireless_keycode == KC_BT_HOST3) ? DEVS_BT3
                                                                   : DEVS_2G4;
            wireless_devs_change(wireless_get_current_devs(), devs, true);
        }
        via_wireless_hold_fired = true;
    }

    // RGB SLEEP TIMER (wireless): when idle exceeds the configured seconds,
    // kick the LPWR state machine into presleep so the existing fade-out ->
    // STOP flow turns the LEDs off. The normal 2min LPWR timeout still applies
    // if this is shorter; whichever fires first wins.
    if (wireless_get_current_devs() != DEVS_USB &&
        lpwr_get_state() == LPWR_NORMAL &&
        timer_elapsed32(usb_led_idle_timer) > ((uint32_t)confinfo.rgb_sleep_wireless * 1000)) {
        lpwr_set_state(LPWR_PRESLEEP);
    }

    // Drive boot/idle LED fades (runs every task cycle).
#ifdef MEASURE_BUILD
    m_t0 = timer_read32();
#endif
    usb_led_idle_task();
#ifdef MEASURE_BUILD
    {
        uint32_t d = timer_read32() - m_t0;
        m_idle_cnt++;
        m_idle_sum += d;
        if (d > m_idle_max) m_idle_max = d;
        d = timer_read32() - m_t_post;
        m_post_cnt++;
        m_post_sum += d;
        if (d > m_post_max) m_post_max = d;
    }
#endif
}

void usb_led_idle_task(void) {
    // Boot fade-in: 0 -> saved brightness V over 3s (after init, runs once).
    if (boot_fade_pending) {
        boot_fade_pending = false;
        boot_fade_active  = true;
        boot_fade_start   = timer_read32();
        // On battery cold-boot rgb_matrix may not be initialized yet and
        // returns v=0; fall back to the stored/max brightness so we don't
        // end up fading 0 -> 0 (which leaves the LEDs dark).
        boot_fade_target  = rgb_matrix_get_hsv().v;
        if (boot_fade_target == 0) {
            boot_fade_target = usb_led_saved_v ? usb_led_saved_v : RGB_MATRIX_MAXIMUM_BRIGHTNESS;
        }
        usb_led_saved_v   = boot_fade_target;
        usb_led_phase     = USB_LED_FADING_IN;
        usb_led_fade_timer = boot_fade_start;
        usb_led_fade_from  = 0;
        usb_led_fade_to    = boot_fade_target;
        gpio_write_pin_low(LED_POWER_EN_PIN);
        usb_led_apply_val(0);
    }
    if (boot_fade_active) {
        uint32_t elapsed = timer_elapsed32(boot_fade_start);
        if (elapsed >= USB_LED_FADE_MS) {
            usb_led_apply_val(boot_fade_target);
            if (boot_fade_target != 0) {
                usb_led_saved_v = boot_fade_target;
            }
            usb_led_phase      = USB_LED_ACTIVE;
            usb_led_idle_timer = timer_read32();
            boot_fade_active   = false;
        } else {
            uint8_t v = (uint8_t)(((uint32_t)boot_fade_target * elapsed) / USB_LED_FADE_MS);
            usb_led_apply_val(v);
            return;
        }
    }

    if (wireless_get_current_devs() == DEVS_USB) {
        switch (usb_led_phase) {
            case USB_LED_ACTIVE: {
                uint8_t current_v = rgb_matrix_get_hsv().v;
                if (current_v != 0) {
                    usb_led_saved_v = current_v;
                }
                if (timer_elapsed32(usb_led_idle_timer) > ((uint32_t)confinfo.rgb_sleep_wired * 1000)) {
                    if (usb_led_saved_v == 0) {
                        usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
                    }
                    usb_led_phase      = USB_LED_FADING_OUT;
                    usb_led_fade_timer = timer_read32();
                    usb_led_fade_from  = usb_led_saved_v;
                    usb_led_fade_to    = 0;
                }
            } break;
            case USB_LED_FADING_OUT: {
                uint8_t  v       = usb_led_scale255();
                uint32_t elapsed = timer_elapsed32(usb_led_fade_timer);
                usb_led_apply_val(v);
                if (elapsed >= USB_LED_FADE_MS) {
                    usb_led_phase = USB_LED_OFF;
                    rgb_matrix_set_color_all(RGB_OFF);
                    gpio_write_pin_high(LED_POWER_EN_PIN);
                }
            } break;
            case USB_LED_OFF:
                // 원본 VIA와 동일하게 즉시 전원 ON + 밝기 복구
                gpio_write_pin_low(LED_POWER_EN_PIN);
                if (usb_led_saved_v == 0) {
                    usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
                }
                usb_led_apply_val(usb_led_saved_v);
                usb_led_phase      = USB_LED_ACTIVE;
                usb_led_idle_timer = timer_read32();
                break;
            case USB_LED_FADING_IN: {
                uint8_t  v       = usb_led_scale255();
                uint32_t elapsed = timer_elapsed32(usb_led_fade_timer);
                usb_led_apply_val(v);
                if (elapsed >= USB_LED_FADE_MS) {
                    if (usb_led_saved_v == 0) {
                        usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
                    }
                    usb_led_apply_val(usb_led_saved_v);
                    usb_led_phase      = USB_LED_ACTIVE;
                    usb_led_idle_timer = timer_read32();
                }
            } break;
            default:
                break;
        }
    } else {
        if (usb_led_phase == USB_LED_FADING_IN) {
            // Smooth wake fade-in (e.g. after wireless STOP sleep).
            uint8_t  v       = usb_led_scale255();
            uint32_t elapsed = timer_elapsed32(usb_led_fade_timer);
            usb_led_apply_val(v);
            if (elapsed >= USB_LED_FADE_MS) {
                if (usb_led_saved_v == 0) {
                    usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
                }
                usb_led_apply_val(usb_led_saved_v);
                usb_led_phase      = USB_LED_ACTIVE;
                usb_led_idle_timer = timer_read32();
            }
            usb_led_idle_timer = timer_read32();
        } else if (usb_led_phase == USB_LED_OFF || usb_led_phase == USB_LED_FADING_OUT) {
            if (usb_led_phase == USB_LED_OFF) {
                gpio_write_pin_low(LED_POWER_EN_PIN);
            }
            uint8_t restore_v = usb_led_saved_v ? usb_led_saved_v : rgb_matrix_get_hsv().v;
            if (restore_v == 0) {
                restore_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
            }
            usb_led_saved_v = restore_v;
            usb_led_apply_val(usb_led_saved_v);
            usb_led_phase      = USB_LED_ACTIVE;
            usb_led_idle_timer = timer_read32();
        } else {
            // USB_LED_ACTIVE: do NOT reset the idle timer here. The wireless
            // RGB SLEEP TIMER check in wireless_post_task() needs this timer to
            // keep counting up to confinfo.rgb_sleep_wireless. It is reset only on a
            // real key press (usb_led_idle_wake) or wake from sleep.
        }
    }
}

// Wireless sleep (2min LPWR timeout): hold the presleep transition while the
// RGB LEDs fade out smoothly, then allow the MCU to enter STOP mode.
bool lpwr_is_allow_presleep_hook(void) {
    if (wireless_get_current_devs() == DEVS_USB) {
        return true;  // wired: no wireless sleep fade
    }

    if (!wls_sleep_fade_active) {
        // First time presleep is requested: remember current brightness and
        // start the fade.
        wls_sleep_fade_active = true;
        wls_sleep_fade_start  = timer_read32();
        usb_led_saved_v       = rgb_matrix_get_hsv().v;
        if (usb_led_saved_v == 0) {
            usb_led_saved_v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
        }
        usb_led_fade_from = usb_led_saved_v;
        usb_led_fade_to   = 0;
    }

    // Drive the fade using the same phase machinery.
    uint32_t elapsed = timer_elapsed32(wls_sleep_fade_start);
    if (elapsed >= USB_LED_FADE_MS) {
        // Fade complete: turn RGB fully off; allow presleep to proceed.
        rgb_matrix_set_color_all(RGB_OFF);
        gpio_write_pin_high(LED_POWER_EN_PIN);
        return true;
    }

    // Linearly scale brightness from saved_v down to 0 over the fade window.
    uint8_t v = (uint8_t)((uint32_t)usb_led_fade_from * (USB_LED_FADE_MS - elapsed) / USB_LED_FADE_MS);
    usb_led_apply_val(v);
    return false;  // keep presleep waiting until fade completes
}

void md_devs_change(uint8_t devs, bool reset) {
    switch (devs) {
        case DEVS_USB: {
            md_send_devctrl(MD_SND_CMD_DEVCTRL_USB);
        } break;
        case DEVS_2G4: {
            md_send_devctrl(MD_SND_CMD_DEVCTRL_2G4);
            if (reset) {
                md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            }
        } break;
        case DEVS_BT1: {
            md_send_devctrl(MD_SND_CMD_DEVCTRL_BT1);
            if (reset) {
                md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            }
        } break;
        case DEVS_BT2: {
            md_send_devctrl(MD_SND_CMD_DEVCTRL_BT2);
            if (reset) {
                md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            }
        } break;
        case DEVS_BT3: {
            md_send_devctrl(MD_SND_CMD_DEVCTRL_BT3);
            if (reset) {
                md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            }
        } break;
        default:
            break;
    }
}

// VialRZ web custom lighting: [cmd, channel=0, valueId, value]
// 0x07=SET, 0x08=GET, 0x09=SAVE. VialRGB uses data[1] >= 0x40 (VIALRGB_GET_INFO etc.),
// so channel 0 cleanly separates custom group-LED traffic from VialRGB.
void raw_hid_receive_kb(uint8_t *data, uint8_t length) {
    (void)length;
    if (data[1] != 0) {
        return;   // not our custom traffic (VialRGB etc.) — leave data[] untouched
    }
    switch (data[0]) {
        case 0x07: {  // SET
            if (data[2] == 5) {  // debounce milliseconds (web-controlled)
                uint8_t ms = data[3];
                if (ms < 5) ms = 5;
                if (ms > 127) ms = 127;
                QS.debounce_ms = ms;
                qmk_settings_set(28, &ms, 1);  // persist via qmk_settings EEPROM
                break;
            }
            if (data[2] == 6 || data[2] == 7) {  // RGB SLEEP TIMER wired/wireless seconds
                uint16_t sec = (uint16_t)data[3] | ((uint16_t)data[4] << 8);
                if (sec < 10) sec = 10;
                if (sec > 3600) sec = 3600;
                if (data[2] == 6) confinfo.rgb_sleep_wired    = sec;
                else              confinfo.rgb_sleep_wireless = sec;
                break;  // eeconfig_update_kb at end persists it
            }
            uint8_t on = data[3] ? 1 : 0;
            switch (data[2]) {
                case 1: confinfo.top_grp   = on; break;
                case 2: confinfo.side_grp  = on; break;
                case 3: confinfo.inner_grp = on; break;
                case 4: confinfo.mono_grp  = on; break;
                case 8: kb_flags.layer_indicator_toggle = on; break;  // web toggle
                case 9: kb_flags.mini_led_caps          = on; break;  // web toggle
                default: return;
            }
            break;
        }
        case 0x08: {  // GET — reply value in data[3] (web reads data[3])
            switch (data[2]) {
                case 1: data[3] = confinfo.top_grp;   break;
                case 2: data[3] = confinfo.side_grp;  break;
                case 3: data[3] = confinfo.inner_grp; break;
                case 4: data[3] = confinfo.mono_grp;  break;
                case 5: data[3] = QS.debounce_ms;     break;  // debounce ms
                case 6:  // RGB SLEEP TIMER wired seconds (little-endian 2 bytes)
                    data[3] = (uint8_t)(confinfo.rgb_sleep_wired & 0xFF);
                    data[4] = (uint8_t)(confinfo.rgb_sleep_wired >> 8);
                    break;
                case 7:  // RGB SLEEP TIMER wireless seconds
                    data[3] = (uint8_t)(confinfo.rgb_sleep_wireless & 0xFF);
                    data[4] = (uint8_t)(confinfo.rgb_sleep_wireless >> 8);
                    break;
                case 8: data[3] = kb_flags.layer_indicator_toggle; break;  // web toggle state
                case 9: data[3] = kb_flags.mini_led_caps;          break;  // web toggle state
                default: return;
            }
            break;
        }
        case 0x09:  // SAVE
            break;
        default:
            return;
    }
    eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
    eeconfig_update_kb_datablock(&kb_flags.raw, 4, sizeof(kb_flags.raw));  // v2.43: persist toggle states
}

bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
    // Wake LEDs on any key press in both wired and wireless modes (RGB SLEEP TIMER).
    if (record->event.pressed) {
        usb_led_idle_wake();
    }

    if (process_record_user(keycode, record) != true) {
        return false;
    }

    switch (keycode) {
        case KC_BT_USB: {
            wireless_devs_change(wireless_get_current_devs(), DEVS_USB, false);
            return false;
        }
        case KC_BT_SW: {
            if (record->event.pressed) {
                current_dev = current_dev->next;
                wireless_devs_change(wireless_get_current_devs(), current_dev->devs, false);
                return false;
            }
        }
        // VIA custom keycodes (plain KC_BT_HOST1/2/3, KC_BT_2_4G): stock-like tap/hold.
        // Tap  = select device, Hold (WIRELESS_TAPPING_TERM) = pairing mode.
        case KC_BT_HOST1:
        case KC_BT_HOST2:
        case KC_BT_HOST3:
        case KC_BT_2_4G: {
            if (record->event.pressed) {
                via_wireless_timer      = timer_read();
                via_wireless_keycode    = keycode;
                via_wireless_hold_fired = false;
            } else {
                if (via_wireless_keycode == keycode && !via_wireless_hold_fired) {
                    uint8_t devs = (keycode == KC_BT_HOST1)   ? DEVS_BT1
                                   : (keycode == KC_BT_HOST2) ? DEVS_BT2
                                   : (keycode == KC_BT_HOST3) ? DEVS_BT3
                                                               : DEVS_2G4;
                    wireless_devs_change(wireless_get_current_devs(), devs, false);
                }
                if (via_wireless_keycode == keycode) {
                    via_wireless_keycode    = 0;
                    via_wireless_hold_fired = false;
                }
            }
            return false;
        }
        case KC_AI_ASSIST: {
            if (record->event.pressed) {
                tap_code16(LGUI(LSFT(KC_F23)));   // Physical Copilot key = Win+Shift+F23
            }
            return false;
        }
        case KC_VOICE_TYPE: {
            if (record->event.pressed) {
                tap_code16(LGUI(KC_H));
            }
            return false;
        }
        case KC_GRP_TOP_TOGG: {
            if (record->event.pressed) {
                confinfo.top_grp = !confinfo.top_grp;
                eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
            }
            return false;
        }
        case KC_GRP_MONO_TOGG: {
            if (record->event.pressed) {
                confinfo.mono_grp = !confinfo.mono_grp;
                eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
            }
            return false;
        }
        case KC_GRP_SIDE_TOGG: {
            if (record->event.pressed) {
                confinfo.side_grp = !confinfo.side_grp;
                eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
            }
            return false;
        }
        case KC_GRP_INNER_TOGG: {
            if (record->event.pressed) {
                confinfo.inner_grp = !confinfo.inner_grp;
                eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
            }
            return false;
        }
#ifdef MEASURE_BUILD
        case KC_F13:
            if (record->event.pressed) {
                measure_dump();
            }
            return false;
#endif
        case KC_CAPS_SIDE: {  // v2.43: Caps Lock side-LED display option (toggle)
            if (record->event.pressed) {
                kb_flags.mini_led_caps = !kb_flags.mini_led_caps;
                eeconfig_update_kb_datablock(&kb_flags.raw, 4, sizeof(kb_flags.raw));
            }
            return false;
        }
        case KC_LAYER_LED_TOGG: {  // v2.43: layer indicator on/off (toggle)
            if (record->event.pressed) {
                kb_flags.layer_indicator_toggle = !kb_flags.layer_indicator_toggle;
                eeconfig_update_kb_datablock(&kb_flags.raw, 4, sizeof(kb_flags.raw));
            }
            return false;
        }
        case KC_LAYER_LED_SHOW: {  // v2.43: layer indicator while held
            layer_ind_mom_active = record->event.pressed;
            return false;
        }
        case LT(0, KC_BT_HOST1): {
            if (record->tap.count && record->event.pressed) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, false);
            } else if (record->event.pressed && *md_getp_state() != MD_STATE_PAIRING) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, true);
            }
            return false;
        }
        case LT(0, KC_BT_HOST2): {
            if (record->tap.count && record->event.pressed) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT2, false);
            } else if (record->event.pressed && *md_getp_state() != MD_STATE_PAIRING) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT2, true);
            }
            return false;
        }
        case LT(0, KC_BT_HOST3): {
            if (record->tap.count && record->event.pressed) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT3, false);
            } else if (record->event.pressed && *md_getp_state() != MD_STATE_PAIRING) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_BT3, true);
            }
            return false;
        }
        case LT(0, KC_BT_2_4G): {
            if (record->tap.count && record->event.pressed) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_2G4, false);
            } else if (record->event.pressed && *md_getp_state() != MD_STATE_PAIRING) {
                wireless_devs_change(wireless_get_current_devs(), DEVS_2G4, true);
            }
            return false;
        }
        default:
            return true;
    }
}

void wireless_devs_change_kb(uint8_t old_devs, uint8_t new_devs, bool reset) {
    if (confinfo.devs != wireless_get_current_devs()) {
        confinfo.devs = wireless_get_current_devs();
        eeconfig_update_kb_datablock(&confinfo.raw, 0, sizeof(confinfo.raw));
    }
}

void blink(uint8_t key_index, uint8_t r, uint8_t g, uint8_t b, bool blink_on) {
    if (blink_on) {
        rgb_matrix_set_color(key_index, r, g, b);
    } else {
        rgb_matrix_set_color(key_index, RGB_OFF);
    }
}

static void usb_led_scale_indicator_color(uint8_t *r, uint8_t *g, uint8_t *b) {
    uint8_t brightness = RGB_MATRIX_MAXIMUM_BRIGHTNESS;

    if (wls_sleep_fade_active && wireless_get_current_devs() != DEVS_USB) {
        uint32_t elapsed = timer_elapsed32(wls_sleep_fade_start);
        if (elapsed >= USB_LED_FADE_MS) {
            *r = 0; *g = 0; *b = 0;
            return;
        }
        // Match base fade-out: saved brightness down to 0 over the fade window.
        brightness = (uint8_t)(((uint32_t)usb_led_saved_v * (USB_LED_FADE_MS - elapsed)) / USB_LED_FADE_MS);
    } else if (boot_fade_active) {
        // Match base boot fade-in: 0 -> boot_fade_target (saved brightness).
        uint32_t elapsed = timer_elapsed32(boot_fade_start);
        if (elapsed >= USB_LED_FADE_MS) {
            brightness = boot_fade_target;
        } else {
            brightness = (uint8_t)(((uint32_t)boot_fade_target * elapsed) / USB_LED_FADE_MS);
        }
    } else if (usb_led_phase == USB_LED_OFF) {
        *r = 0; *g = 0; *b = 0;
        return;
    } else if (usb_led_phase == USB_LED_FADING_OUT || usb_led_phase == USB_LED_FADING_IN) {
        // Match base phase fade (0..fade_to range, e.g. 0..saved_v).
        brightness = usb_led_scale255();
    } else {
        // Steady state: follow the user's current brightness (VIA brightness
        // control must affect the top-group indicator LEDs too).
        brightness = rgb_matrix_get_hsv().v;
    }

    // Scale by absolute matrix brightness (0..RGB_MATRIX_MAXIMUM_BRIGHTNESS) so
    // indicators follow the same brightness curve as the base effect without
    // double-scaling (indicator colors are already max-intensity constants).
    *r = (uint8_t)(((uint16_t)(*r) * brightness) / RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    *g = (uint8_t)(((uint16_t)(*g) * brightness) / RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    *b = (uint8_t)(((uint16_t)(*b) * brightness) / RGB_MATRIX_MAXIMUM_BRIGHTNESS);
}

static void grp_top_apply(uint8_t idx, uint8_t r, uint8_t g, uint8_t b, bool on) {
    // Top group (0~4): exactly one LED on at a time
    for (uint8_t i = 0; i <= 4; i++) {
        rgb_matrix_set_color(i, RGB_OFF);
    }
    if (on) {
        usb_led_scale_indicator_color(&r, &g, &b);
        rgb_matrix_set_color(idx, r, g, b);
    }
}

/* v2.43: layer indicator on inner LEDs 8~15.
 * Order: [11,10,9,8,15,14,13,12] (bottom->up, left then right). */
static const uint8_t layer_ind_leds[8] = { 11, 10, 9, 8, 15, 14, 13, 12 };

/* v2.46: layer transition = fade out to black + fade in.
 * v2.51: halved to 75ms per phase (2x faster) — 0.075s out + 0.075s in. */
#define LAYER_IND_FADE_MS 75

enum {
    IND_IDLE = 0,
    IND_FADE_OUT,
    IND_FADE_IN
};

static uint8_t ind_from[8][3];
static uint8_t ind_target[8][3];
static uint8_t ind_display[8][3];
static uint32_t ind_trans_start;
static bool    ind_has_state = false;
static uint8_t ind_phase = IND_IDLE;
static uint8_t ind_fade_mask = 0;  // bit i = LED i actually changed color

static void ind_copy_colors(uint8_t dst[8][3], const uint8_t src[8][3]) {
    for (uint8_t i = 0; i < 8; i++) {
        dst[i][0] = src[i][0];
        dst[i][1] = src[i][1];
        dst[i][2] = src[i][2];
    }
}

static void layer_indicator_targets(uint8_t colors[8][3]) {
    uint8_t layer = (uint8_t)get_highest_layer(layer_state);
    if (layer == 0) {
        for (uint8_t i = 0; i < 8; i++) {
            colors[i][0] = 0xFF; colors[i][1] = 0x72; colors[i][2] = 0x00;  // GOLD
        }
        return;
    }
    if (layer <= 8) {
        for (uint8_t i = 0; i < 8; i++) {
            colors[i][0] = 0xFF; colors[i][1] = 0x72; colors[i][2] = 0x00;  // GOLD
        }
        for (uint8_t i = 0; i < layer && i < 8; i++) {
            colors[i][0] = 0x00; colors[i][1] = 0xF6; colors[i][2] = 0xFF;  // CYAN
        }
        return;
    }
    // Layers 9~15: CYAN background + PINK 1~7 from the LEFT BOTTOM upward.
    // LED order [11,10,9,8,15,14,13,12] — index 0 is the left-bottom LED.
    for (uint8_t i = 0; i < 8; i++) {
        colors[i][0] = 0x00; colors[i][1] = 0xF6; colors[i][2] = 0xFF;  // CYAN
    }
    uint8_t count = (layer >= 9 && layer <= 15) ? (uint8_t)(layer - 8) : 0;
    for (uint8_t i = 0; i < count && i < 7; i++) {
        colors[i][0] = 0xFF; colors[i][1] = 0x00; colors[i][2] = 0x30;  // PINK
    }
}

static void layer_indicator_render(void) {
    uint8_t target[8][3];
    layer_indicator_targets(target);

    if (!ind_has_state) {
        // First frame: show the initial layer instantly (no boot animation).
        ind_copy_colors(ind_target, target);
        ind_copy_colors(ind_display, target);
        ind_trans_start = timer_read32();
        ind_has_state = true;
    } else if (ind_phase == IND_IDLE) {
        // Only LEDs whose color actually changes get the fade animation.
        uint8_t changed_mask = 0;
        for (uint8_t i = 0; i < 8; i++) {
            if (target[i][0] != ind_target[i][0] ||
                target[i][1] != ind_target[i][1] ||
                target[i][2] != ind_target[i][2]) {
                changed_mask |= (uint8_t)(1 << i);
            }
        }
        if (changed_mask) {
            ind_copy_colors(ind_from, ind_display);
            ind_copy_colors(ind_target, target);
            ind_fade_mask = changed_mask;
            ind_trans_start = timer_read32();
            ind_phase = IND_FADE_OUT;
        }
    }

    uint32_t elapsed = timer_elapsed32(ind_trans_start);

    if (ind_phase == IND_FADE_OUT) {
        if (elapsed >= LAYER_IND_FADE_MS) {
            for (uint8_t i = 0; i < 8; i++) {
                if (ind_fade_mask & (1 << i)) {
                    ind_display[i][0] = ind_display[i][1] = ind_display[i][2] = 0;
                } else {
                    // Unchanged LED: keep its color instantly (no flicker).
                    // NOTE: copy ONE row inline — ind_copy_colors(dst+i,src+i)
                    // would copy 8 rows and overflow the array (v2.47 bug).
                    ind_display[i][0] = ind_target[i][0];
                    ind_display[i][1] = ind_target[i][1];
                    ind_display[i][2] = ind_target[i][2];
                }
            }
            ind_phase = IND_FADE_IN;
            ind_trans_start = timer_read32();
            elapsed = 0;
        } else {
            uint16_t remain = LAYER_IND_FADE_MS - elapsed;
            for (uint8_t i = 0; i < 8; i++) {
                if (ind_fade_mask & (1 << i)) {
                    for (uint8_t c = 0; c < 3; c++) {
                        ind_display[i][c] = (uint8_t)((uint16_t)ind_from[i][c] * remain / LAYER_IND_FADE_MS);
                    }
                }
            }
        }
    }

    if (ind_phase == IND_FADE_IN) {
        elapsed = timer_elapsed32(ind_trans_start);
        if (elapsed >= LAYER_IND_FADE_MS) {
            // Copy all 8 rows once (the old per-row loop overflowed the array).
            ind_copy_colors(ind_display, ind_target);
            ind_phase = IND_IDLE;
        } else {
            for (uint8_t i = 0; i < 8; i++) {
                if (ind_fade_mask & (1 << i)) {
                    for (uint8_t c = 0; c < 3; c++) {
                        ind_display[i][c] = (uint8_t)((uint16_t)ind_target[i][c] * elapsed / LAYER_IND_FADE_MS);
                    }
                }
            }
        }
    }

    for (uint8_t i = 0; i < 8; i++) {
        rgb_matrix_set_color(layer_ind_leds[i], ind_display[i][0], ind_display[i][1], ind_display[i][2]);
    }
}

static bool layer_indicator_active(void) {
    return kb_flags.layer_indicator_toggle || layer_ind_mom_active;
}

bool rgb_matrix_indicators_advanced_kb(uint8_t led_min, uint8_t led_max) {
#ifdef MEASURE_BUILD
    {
        uint32_t now = timer_read32();
        if (!m_suppress_iter && m_rgb_last) {
            uint32_t d = now - m_rgb_last;
            if (d > m_rgb_max) m_rgb_max = d;
        }
        m_rgb_last = now;
    }
#endif
    rgb_freeze_task(false);
    rgb_freeze_apply_snapshot();
    blink_index = blink_index + 1;
    blink_fast  = (blink_index % 64 == 0) ? !blink_fast : blink_fast;
    blink_slow  = (blink_index % 128 == 0) ? !blink_slow : blink_slow;

    if (usb_led_phase == USB_LED_OFF && wireless_get_current_devs() == DEVS_USB) {
        if (led_min <= led_max) {
            rgb_matrix_set_color_all(RGB_OFF);
        }
        return false;
    }

    if (!rgb_matrix_indicators_advanced_user(led_min, led_max)) {
        return false;
    }

    // --- Group Top (LED 0~4): exactly one LED on ---
    {
        uint8_t st = *md_getp_state();
        bool    show = true;
        if (confinfo.devs != DEVS_USB) {
            if (st == MD_STATE_PAIRING) {
                show = blink_fast;
            } else if (st != MD_STATE_CONNECTED) {
                show = blink_slow;
            }
        }
        bool top_show = show && confinfo.top_grp;
        // Monochrome mode: force every mode indicator to warm white.
        uint8_t cr, cg, cb;
        if (confinfo.mono_grp) {
            cr = 0xC8; cg = 0xB4; cb = 0x96;
        }
        switch (confinfo.devs) {
            case DEVS_USB:
                cr = confinfo.mono_grp ? cr : 0x00; cg = confinfo.mono_grp ? cg : 0xC8; cb = confinfo.mono_grp ? cb : 0xC8;
                grp_top_apply(0, cr, cg, cb, top_show);  // cyan (or warm white in mono)
                break;
            case DEVS_BT1:
                grp_top_apply(1, confinfo.mono_grp ? cr : 0xC8, confinfo.mono_grp ? cg : 0xB4, confinfo.mono_grp ? cb : 0x96, top_show);  // warm white
                break;
            case DEVS_BT2:
                grp_top_apply(2, confinfo.mono_grp ? cr : 0xC8, confinfo.mono_grp ? cg : 0xB4, confinfo.mono_grp ? cb : 0x96, top_show);
                break;
            case DEVS_BT3:
                grp_top_apply(3, confinfo.mono_grp ? cr : 0xC8, confinfo.mono_grp ? cg : 0xB4, confinfo.mono_grp ? cb : 0x96, top_show);
                break;
            case DEVS_2G4:
                grp_top_apply(4, confinfo.mono_grp ? cr : 0xC8, confinfo.mono_grp ? cg : 0x00, confinfo.mono_grp ? cb : 0xC8, top_show);  // purple (or warm white in mono)
                break;
            default:
                for (uint8_t i = 0; i <= 4; i++) rgb_matrix_set_color(i, RGB_OFF);
                break;
        }
    }

    // --- Group Side (LED 5~7) ---
    if (!confinfo.side_grp) {
        rgb_matrix_set_color(5, RGB_OFF);
        rgb_matrix_set_color(6, RGB_OFF);
        rgb_matrix_set_color(7, RGB_OFF);
    } else {
        // v2.43: Caps Lock side-LED display (option kb_flags.mini_led_caps),
        // shown on both wired and wireless when enabled.
        bool show_caps_side = kb_flags.mini_led_caps && host_keyboard_led_state().caps_lock;
        if (show_caps_side) {
            for (uint8_t i = 5; i <= 7; i++) {
                rgb_matrix_set_color(i, 0xFF, 0xED, 0xD6);
            }
        } else if (confinfo.devs != DEVS_USB) {
            // Wireless: battery level indicator (unchanged when caps side is off)
            uint8_t bat = *md_getp_bat();
            for (uint8_t i = 5; i <= 7; i++) rgb_matrix_set_color(i, RGB_OFF);
            if (bat >= 67) {
                uint8_t r=0x00,g=0xC8,b=0xC8; usb_led_scale_indicator_color(&r,&g,&b);
                rgb_matrix_set_color(5, r, g, b);
                rgb_matrix_set_color(6, r, g, b);
                rgb_matrix_set_color(7, r, g, b);
            } else if (bat >= 34) {
                uint8_t r=0xC8,g=0x00,b=0xC8; usb_led_scale_indicator_color(&r,&g,&b);
                rgb_matrix_set_color(5, r, g, b);
                rgb_matrix_set_color(6, r, g, b);
            } else {
                uint8_t r=0xC8,g=0x00,b=0x00; usb_led_scale_indicator_color(&r,&g,&b);
                rgb_matrix_set_color(5, r, g, b);
            }
        }
        // Wired without caps side display: keep effect colors as-is
    }

    // --- Group Inner (LED 8~15) ---
    if (!confinfo.inner_grp) {
        for (uint8_t j = 8; j <= 15; j++) {
            rgb_matrix_set_color(j, RGB_OFF);
        }
    } else if (layer_indicator_active()) {
        // v2.43: layer indicator takes priority over the caps-lock inner view
        layer_indicator_render();
    } else if (!kb_flags.mini_led_caps && host_keyboard_led_state().caps_lock) {
        // v2.44: when KC_CAPS_SIDE is on, Caps Lock white moves to side LEDs only
        // (inner LEDs stay in their current effect/layer colors).
        for (uint8_t j = 8; j <= 15; j++) {
            uint8_t r = 0xFF, g = 0xED, b = 0xD6;
            usb_led_scale_indicator_color(&r, &g, &b);
            rgb_matrix_set_color(j, r, g, b);
        }
    } else {
        // keep effect colors as-is
    }

    return true;
}

// Temporary work around for WS2812 pin init
void board_init(void) {
    gpio_set_pin_output(WS2812_DI_PIN);
    gpio_write_pin_low(WS2812_DI_PIN);
}

// Force MCU reset on unhandled_exception
void _unhandled_exception(void) {
    mcu_reset();
}

// Exprimental change to fix duplicate and hung key presses on wireless
void wireless_send_nkro(report_nkro_t *report) {
    static report_keyboard_t temp_report_keyboard                 = {0};
    uint8_t                  wls_report_nkro[MD_SND_CMD_NKRO_LEN] = {0};

#ifdef NKRO_ENABLE
    if (report != NULL) {
        report_nkro_t temp_report_nkro = *report;
        uint8_t       key_count        = 0;

        temp_report_keyboard.mods = temp_report_nkro.mods;
        for (uint8_t i = 0; i < NKRO_REPORT_BITS; i++) {
            key_count += __builtin_popcount(temp_report_nkro.bits[i]);
        }

        /*
         * Use NKRO for sending when more than 6 keys are pressed
         * to solve the issue of the lack of a protocol flag in wireless mode.
         */

        for (uint8_t i = 0; i < key_count; i++) {
            uint8_t usageid;
            uint8_t idx, n = 0;

            for (n = 0; n < NKRO_REPORT_BITS && !temp_report_nkro.bits[n]; n++) {
            }
            usageid = (n << 3) | biton(temp_report_nkro.bits[n]);
            del_key_bit(&temp_report_nkro, usageid);

            for (idx = 0; idx < WLS_KEYBOARD_REPORT_KEYS; idx++) {
                if (temp_report_keyboard.keys[idx] == usageid) {
                    goto next;
                }
            }

            for (idx = 0; idx < WLS_KEYBOARD_REPORT_KEYS; idx++) {
                if (temp_report_keyboard.keys[idx] == 0x00) {
                    temp_report_keyboard.keys[idx] = usageid;
                    break;
                }
            }
        next:
            if (idx == WLS_KEYBOARD_REPORT_KEYS && (usageid < (MD_SND_CMD_NKRO_LEN * 8))) {
                wls_report_nkro[usageid / 8] |= 0x01 << (usageid % 8);
            }
        }

        temp_report_nkro = *report;

        // find key up and del it.
        uint8_t nkro_keys = key_count;
        for (uint8_t i = 0; i < WLS_KEYBOARD_REPORT_KEYS; i++) {
            report_nkro_t found_report_nkro;
            uint8_t       usageid = 0x00;
            uint8_t       n;

            found_report_nkro = temp_report_nkro;

            for (uint8_t c = 0; c < nkro_keys; c++) {
                for (n = 0; n < NKRO_REPORT_BITS && !found_report_nkro.bits[n]; n++) {
                }
                usageid = (n << 3) | biton(found_report_nkro.bits[n]);
                del_key_bit(&found_report_nkro, usageid);
                if (usageid == temp_report_keyboard.keys[i]) {
                    del_key_bit(&temp_report_nkro, usageid);
                    nkro_keys--;
                    break;
                }
            }

            if (usageid != temp_report_keyboard.keys[i]) {
                temp_report_keyboard.keys[i] = 0x00;
            }
        }

    } else {
        memset(&temp_report_keyboard, 0, sizeof(temp_report_keyboard));
    }
#endif
    void wireless_task(void);
    bool smsg_is_busy(void);
#ifdef MEASURE_BUILD
    uint32_t m_nkro_t0 = timer_read32();
#endif
    while (smsg_is_busy()) {
        wireless_task();
    }
#ifdef MEASURE_BUILD
    {
        uint32_t d = timer_read32() - m_nkro_t0;
        m_nkro_cnt++;
        m_nkro_sum += d;
        if (d > m_nkro_max) m_nkro_max = d;
    }
#endif
    extern host_driver_t wireless_driver;
    wireless_driver.send_keyboard(&temp_report_keyboard);
    md_send_nkro(wls_report_nkro);
}

#ifdef MEASURE_BUILD
void measure_rec(uint8_t id, uint32_t d) {
    if (m_suppress_iter || id >= M_COUNT) {
        return;
    }
    m_dur_cnt[id]++;
    if (d > m_dur_max[id]) {
        m_dur_max[id] = d;
    }
}

void measure_end_iter(void) {
    m_suppress_iter = false;
}

void measure_house_hook(uint32_t d) {
    measure_rec(M_WIRE, d);
}

static void measure_dump(void) {
    char buf[280];
    int  n = snprintf(buf, sizeof(buf),
                      "M4 sc:%lu/%lu ri:%lu kb:%lu(mtx:%lu ms:%lu ac:%lu q:%lu rb:%lu tl:%lu) pre:%lu pst:%lu hid:%lu def:%lu hk:%lu wr:%lu wl:%lu/%lu con:%lu/%lu\n",
                      (unsigned long)m_scan_max, (unsigned long)m_scan_cnt,
                      (unsigned long)m_rgb_max,
                      (unsigned long)m_dur_max[M_KB],
                      (unsigned long)m_dur_max[M_MTX], (unsigned long)m_dur_max[M_MSCAN], (unsigned long)m_dur_max[M_ACT],
                      (unsigned long)m_dur_max[M_QTM], (unsigned long)m_dur_max[M_RBT], (unsigned long)m_dur_max[M_TAIL],
                      (unsigned long)m_dur_max[M_PRE], (unsigned long)m_dur_max[M_PST],
                      (unsigned long)m_dur_max[M_HID], (unsigned long)m_dur_max[M_DEF],
                      (unsigned long)m_dur_max[M_HK], (unsigned long)m_dur_max[M_WIRE],
                      (unsigned long)m_dur_max[M_WL], (unsigned long)m_dur_cnt[M_WL],
                      (unsigned long)m_dur_max[M_CON], (unsigned long)m_dur_cnt[M_CON]);
    if (n > 0) {
        send_string(buf);
    }
    m_scan_cnt = m_scan_max = 0;
    m_rgb_max = 0;
    m_post_cnt = m_post_sum = m_post_max = 0;
    m_freeze_cnt = m_freeze_sum = m_freeze_max = 0;
    m_idle_cnt = m_idle_sum = m_idle_max = 0;
    m_nkro_cnt = m_nkro_sum = m_nkro_max = 0;
    memset(m_dur_max, 0, sizeof(m_dur_max));
    memset(m_dur_cnt, 0, sizeof(m_dur_cnt));
    // Reset interval baselines and suppress remaining outer hooks of this F13
    // iteration so send_string() does not pollute the next dump.
    m_scan_last     = 0;
    m_rgb_last      = 0;
    m_suppress_iter = true;
}

void matrix_scan_kb(void) {
    uint32_t now = timer_read32();
    if (!m_suppress_iter && m_scan_last) {
        uint32_t d = now - m_scan_last;
        m_scan_cnt++;
        if (d > m_scan_max) m_scan_max = d;
    }
    m_scan_last = now;
}
#endif
