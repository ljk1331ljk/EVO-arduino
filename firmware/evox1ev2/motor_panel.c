// SWD mailbox: one atomic command word. A sequence byte distinguishes clicks.
#include "pico/stdlib.h"
#include "hardware/structs/watchdog.h"
#include "hardware/regs/watchdog.h"

static const uint pins[][2] = {{4,5},{6,7},{12,13},{14,15},{24,25},{26,27}};
static const uint nsleep = 28;
volatile uint32_t panel_command, panel_ack, panel_active, panel_ready;

static void output_low(uint pin) {
    gpio_init(pin);
    gpio_put(pin, false);
    gpio_set_dir(pin, GPIO_OUT);
}

int main(void) {
    hw_clear_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
    output_low(nsleep);
    for (uint i = 0; i < count_of(pins); ++i) {
        output_low(pins[i][0]);
        output_low(pins[i][1]);
    }
    panel_ready = 0x45564f31;
    while (true) {
        uint32_t cmd = panel_command;
        if (cmd == panel_ack) { tight_loop_contents(); continue; }
        uint port = cmd & 0xf, reverse = (cmd >> 4) & 1, duty = (cmd >> 8) & 0xff;
        if (port >= 1 && port <= 6 && duty >= 1 && duty <= 100) {
            // Allow the previous output to coast before a direction change.
            busy_wait_ms(100);
            if (panel_command != cmd) continue;
            uint pin = pins[port-1][reverse];
            gpio_put(nsleep, true);
            busy_wait_ms(5);
            panel_active = cmd;
            panel_ack = cmd;
            uint64_t end = time_us_64() + 2000000;
            while (panel_command == cmd && time_us_64() < end) {
                gpio_put(pin, true);
                busy_wait_us_32(duty * 10);
                gpio_put(pin, false);
                if (duty < 100) busy_wait_us_32((100-duty) * 10);
            }
            gpio_put(nsleep, false);
            panel_active = 0;
        } else {
            gpio_put(nsleep, false);
            panel_ack = cmd;
        }
    }
}
