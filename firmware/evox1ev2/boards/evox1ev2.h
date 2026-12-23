#ifndef EVO_X1EV2_BOARD_H
#define EVO_X1EV2_BOARD_H
pico_board_cmake_set(PICO_PLATFORM, rp2350)
#define PICO_RP2350A 0
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (2 * 1024 * 1024))
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_FLASH_SPI_CLKDIV 4
#define PICO_RP2350_A2_SUPPORTED 1
pico_board_cmake_set_default(PICO_RP2350_A2_SUPPORTED, 1)
#endif
