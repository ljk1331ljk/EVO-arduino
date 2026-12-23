#ifndef EVO_SELECTED_CONTROLLER_H
#define EVO_SELECTED_CONTROLLER_H
#include "ControllerDefinition.h"
#if defined(EVO_BOARD_X1E) + defined(EVO_BOARD_X1P) + defined(EVO_BOARD_X1EV2) > 1
#error "Multiple EVO controllers selected."
#elif defined(EVO_BOARD_X1E)
#include "EvoX1E.h"
using SelectedEvoController = EvoX1E;
#elif defined(EVO_BOARD_X1P)
#include "EvoX1P.h"
using SelectedEvoController = EvoX1P;
#elif defined(EVO_BOARD_X1EV2)
#include "../EvoX1EV2.h"
using SelectedEvoController = EvoX1EV2;
#else
#error "No EVO controller selected. Define EVO_BOARD_X1E, EVO_BOARD_X1P or EVO_BOARD_X1EV2."
#endif
#endif
