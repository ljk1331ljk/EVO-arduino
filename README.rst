EVO Arduino Library
===================

One library supports the EVO X1E, the EVO X1P and the EvoX1EV2. The program names its board:

.. code-block:: cpp

   #include <Evo.h>

   EvoX1E evo; // or EvoX1P evo; or EvoX1EV2 evo;

The EvoX1E needs no other setting. For the EvoX1P and the EvoX1EV2, select the same board:

- Arduino IDE: add ``https://raw.githubusercontent.com/ljk1331ljk/EVO-arduino/main/boards/package_evo_index.json``
  to the additional boards manager URLs, install **Evo Boards** (it needs the esp32 boards by
  Espressif Systems, version 3 or newer) and choose the board in Tools > Board.
- PlatformIO: copy the file of the board from ``boards/platformio`` to a folder ``boards`` in the
  project, and use ``board = evox1p`` or ``board = evox1ev2``. See ``examples/PlatformIO``.

Documentation: https://evo.readthedocs.io

The board also remembers which board it is, in a place that uploads do not overwrite. If that is not
the board you selected, ``evo.begin()`` prints a warning to ``Serial``, so call ``Serial.begin()``
before it. The program still runs. The EvoX1EV2 saves its name by itself; the EvoX1E and EvoX1P get
theirs from the Evo MicroPython firmware. A full erase of the flash removes it.

Moving in mm and degrees
------------------------

On the EvoX1EV2, ``EvoMotor`` and ``EvoMotorPair`` also have functions
with the names and units of Pybricks, such as ``run_angle()``, ``straight()``
and ``turn()``. ``Hub``, ``ColorSensor``, ``DistanceSensor`` and ``IMU`` work on
every board. See `PYBRICKS.md <PYBRICKS.md>`_ and ``examples/EvoX1EV2``.

EvoX1EV2
--------

RP2354B firmware, SPI updates, pin mappings and initial SWD programming
instructions are in `firmware/evox1ev2/README.md <firmware/evox1ev2/README.md>`_.
