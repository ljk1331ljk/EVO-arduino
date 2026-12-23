EVO Arduino Library
===================

One library supports the EVO X1E, the EVO X1P and the EvolutionX1E V4.0 (EvoX1EV2). Controller selection is made at
compile time and user code instantiates the concrete controller:

.. code-block:: cpp

   #include <Evo.h>

   EvoX1E evo; // Build with -DEVO_BOARD_X1E

Use ``EvoX1P evo`` with ``-DEVO_BOARD_X1P`` for the X1P, and ``EvoX1EV2 evo``
with ``-DEVO_BOARD_X1EV2`` for the EvolutionX1E V4.0. A copy-ready
PlatformIO project is available in ``examples/PlatformIO``.

Documentation: https://evo.readthedocs.io

Moving in mm and degrees
------------------------

On the EvolutionX1E V4.0, ``EvoMotor`` and ``EvoMotorPair`` also have functions
with the names and units of Pybricks, such as ``run_angle()``, ``straight()``
and ``turn()``. ``Hub``, ``ColorSensor``, ``DistanceSensor`` and ``IMU`` work on
every board. See `PYBRICKS.md <PYBRICKS.md>`_ and ``examples/EvoX1EV2``.

EvolutionX1E V4.0 (EvoX1EV2)
----------------------------

RP2354B firmware, SPI updates, pin mappings and initial SWD programming
instructions are in `firmware/evox1ev2/README.md <firmware/evox1ev2/README.md>`_.
