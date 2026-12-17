// One-shot SRAM diagnostic for EvolutionX1E V4.0. Read stage over SWD.
#include "pico/stdlib.h"
#include "hardware/structs/watchdog.h"
#include "hardware/regs/watchdog.h"

static const uint motor_pins[][2] = {
    {4, 5}, {6, 7}, {12, 13}, {14, 15}, {24, 25}, {26, 27}
};
static const uint nsleep = 28;
volatile uint32_t motor_test_stage;

static void init_low(uint pin) {
    gpio_init(pin);
    gpio_put(pin, false);
    gpio_set_dir(pin, GPIO_OUT);
}

int main(void) {
    hw_clear_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
    init_low(nsleep);
    for (uint m = 0; m < count_of(motor_pins); ++m) {
        init_low(motor_pins[m][0]);
        init_low(motor_pins[m][1]);
    }
    gpio_put(nsleep, true);
    motor_test_stage = 10; // Awake, outputs low, five-second meter window.
    sleep_ms(5000);
    for (uint m = 0; m < count_of(motor_pins); ++m) {
        motor_test_stage = m + 1;
        // Direct GPIO at nominal 1 kHz and 50% duty, independent of hardware PWM.
        for (uint cycle = 0; cycle < 2000; ++cycle) {
            gpio_put(motor_pins[m][0], true);
            busy_wait_us_32(500);
            gpio_put(motor_pins[m][0], false);
            busy_wait_us_32(500);
        }
        sleep_ms(500);
    }
    gpio_put(nsleep, false);
    motor_test_stage = 100; // Sequence complete, all drivers asleep.
    for (;;) tight_loop_contents();
}
