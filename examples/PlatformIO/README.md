# EVO PlatformIO example

Open this folder as a PlatformIO project. Select the `EVO_X1E`,
`EVO_X1P` or `EVO_X1EV2` (EvolutionX1E V4.0) environment, then build and upload normally.

From a terminal in this folder:

```text
pio run -e EVO_X1E
pio run -e EVO_X1P
pio run -e EVO_X1EV2
```

The shared environment contains the framework, local library dependency,
USB serial setting, and C++17 requirement. Each controller environment only
selects its PlatformIO board and compile-time EVO controller definition.
