#ifndef EVO_SELECTED_CONTROLLER_H
#define EVO_SELECTED_CONTROLLER_H
#include "BoardChoice.h"
// All boards, so that a program for another board gets a clear error from its board object.
#include "EvoX1E.h"
#include "EvoX1P.h"
#include "../EvoX1EV2.h"
#if defined(EVO_BOARD_X1E)
using SelectedEvoController = EvoX1E;
#elif defined(EVO_BOARD_X1P)
using SelectedEvoController = EvoX1P;
#else
using SelectedEvoController = EvoX1EV2;
#endif
#endif
