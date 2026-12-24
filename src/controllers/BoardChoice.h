#ifndef EVO_BOARD_CHOICE_H
#define EVO_BOARD_CHOICE_H
/**
 * The board that the library is compiled for. The Evo board package (Arduino IDE) and the
 * board files for PlatformIO define EVO_BOARD_X1E, EVO_BOARD_X1P or EVO_BOARD_X1EV2.
 * Without any of them it is the X1E, so programs for the X1E need no setup.
 */
#if defined(EVO_BOARD_X1E) + defined(EVO_BOARD_X1P) + defined(EVO_BOARD_X1EV2) > 1
#error "More than one Evo board is selected. Keep one of EVO_BOARD_X1E, EVO_BOARD_X1P and EVO_BOARD_X1EV2."
#elif !defined(EVO_BOARD_X1E) && !defined(EVO_BOARD_X1P) && !defined(EVO_BOARD_X1EV2)
#define EVO_BOARD_X1E
#endif

#if defined(EVO_BOARD_X1E)
#define EVO_CHOSEN_BOARD 1
#define evoLibraryBuiltForThisBoard evo_library_is_built_for_EVO_BOARD_X1E
#elif defined(EVO_BOARD_X1P)
#define EVO_CHOSEN_BOARD 2
#define evoLibraryBuiltForThisBoard evo_library_is_built_for_EVO_BOARD_X1P
#else
#define EVO_CHOSEN_BOARD 3
#define evoLibraryBuiltForThisBoard evo_library_is_built_for_EVO_BOARD_X1EV2
#endif

/** Fails to link if the program and the library are compiled for different boards, which
 * happens when a program has #define EVO_BOARD_... instead of a build flag. */
void evoLibraryBuiltForThisBoard();

#endif
