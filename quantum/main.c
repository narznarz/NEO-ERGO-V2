/* Copyright 2021 QMK
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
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

#include "keyboard.h"

#ifdef MEASURE_BUILD
void measure_rec(uint8_t id, uint32_t d);
void measure_end_iter(void);
#    define MEASURE_PRE 0
#    define MEASURE_KB  1
#    define MEASURE_PST 2
#    define MEASURE_HID 3
#    define MEASURE_DEF 4
#    define MEASURE_HK  5
#    define MEASURE_RUN(id, stmt)                        \
        do {                                             \
            uint32_t m_t0_ = timer_read32();             \
            stmt;                                        \
            measure_rec((id), timer_read32() - m_t0_);   \
        } while (0)
#else
#    define MEASURE_RUN(id, stmt) stmt
#endif

void platform_setup(void);

void protocol_setup(void);
void protocol_pre_init(void);
void protocol_post_init(void);
void protocol_pre_task(void);
void protocol_post_task(void);

// Bodge as refactoring this area sucks....
void protocol_keyboard_task(void) __attribute__((weak));
void protocol_keyboard_task(void) {
    keyboard_task();
}

/** \brief Main
 *
 * FIXME: Needs doc
 */
int main(void) __attribute__((weak));
int main(void) {
    platform_setup();
    protocol_setup();
    keyboard_setup();

    protocol_pre_init();
    keyboard_init();
    protocol_post_init();

    /* Main loop */
    while (true) {
        MEASURE_RUN(MEASURE_PRE, protocol_pre_task());
        MEASURE_RUN(MEASURE_KB, protocol_keyboard_task());
        MEASURE_RUN(MEASURE_PST, protocol_post_task());

#ifdef RAW_ENABLE
        void raw_hid_task(void);
        MEASURE_RUN(MEASURE_HID, raw_hid_task());
#endif

#ifdef CONSOLE_ENABLE
        void console_task(void);
        console_task();
#endif

#ifdef QUANTUM_PAINTER_ENABLE
        // Run Quantum Painter task
        void qp_internal_task(void);
        qp_internal_task();
#endif

#ifdef DEFERRED_EXEC_ENABLE
        // Run deferred executions
        void deferred_exec_task(void);
        MEASURE_RUN(MEASURE_DEF, deferred_exec_task());
#endif // DEFERRED_EXEC_ENABLE

        MEASURE_RUN(MEASURE_HK, housekeeping_task());
#ifdef MEASURE_BUILD
        measure_end_iter();
#endif
    }
}
