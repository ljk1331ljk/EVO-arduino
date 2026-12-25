#ifndef EVO_BOARD_ID_H
#define EVO_BOARD_ID_H

/**
 * Which Evo board this is, saved in NVS and shared with the MicroPython firmware. The format is
 * described in ports/esp32/EVO_BOARD_ID.md of EVO-micropython: namespace "evo_id", key "board",
 * a blob with the text "model,revision,source".
 */
struct EvoBoardId
{
    char model[64];    // EvoX1E, EvoX1P, EvoX1EV2 or the name of a later board
    char revision[64]; // such as 4.0, often empty
    char source[64];   // build, hw or user

    /** False if nothing readable is saved. */
    static bool read(EvoBoardId &id);

    /**
     * Prints a warning if another board is saved than the one the program was made for.
     * With confirmed = true the hardware has shown that it is this model, which is then saved,
     * unless the saved value was set by hand. Never stops the program.
     */
    static void check(const char *model, bool confirmed);
};

#endif
