# How changes reach main

| Step | Branch | What happens |
|---|---|---|
| 1 | `feature/<name>` | Work on one change |
| 2 | `develop` | Finished changes come together, by pull request |
| 3 | `v<version>-staging` | Made from `develop` for a release. Only fixes and documentation. Test it on every board, and tag it `v<version>_beta` to try it out |
| 4 | `main` | Pull request from staging, then tag `v<version>` and publish the release |
| 5 | `v<version>-bugfix` | Fixes for a release: pull request to `main`, then merge `main` into `develop` |

GitHub compiles every example for the X1E, X1P and EvoX1EV2 on each push and pull request (`.github/workflows/build.yml`). Merge only when it is green. It cannot test a robot, so do that in step 3.

To compile the examples of one board yourself: `python tools/build_examples.py X1EV2`

## The board choice

`boards/` has the Evo boards for the Arduino IDE (`arduino/`) and PlatformIO (`platformio/`). They only set `EVO_BOARD_X1E`, `EVO_BOARD_X1P` or `EVO_BOARD_X1EV2` and the ESP32-S3 options. All code stays in the library. Without a choice the library is built for the X1E.

To publish a version of the Arduino IDE package:

1. Set the version in `boards/arduino/platform.txt` and run `python tools/board_package.py`. It writes the zip file to `.board-package/` and updates `boards/package_evo_index.json`.
2. Make a GitHub release with the tag `boards-v<version>`, not marked as latest, and attach the zip file.
3. Merge the new `package_evo_index.json` into `main`. The Boards Manager of every user reads it from there.

Publish the zip file before the index. A published zip file must never change: use a new version. To try the package without publishing it, copy `.board-package/hardware` to the Arduino sketchbook folder.

Compile the examples with a new version of the esp32 package before you recommend it, because the Evo boards use its compiler and upload settings.

## Before 2.0.0 goes to main

`main` has a revert (02b4704) of the first EvoX1EV2 support, so a direct merge of `main` conflicts and drops those files. Undo the revert first, on the staging branch:

```text
git fetch origin
git switch -c restore-evox1ev2 origin/main
git revert 02b4704
git switch v2.0.0-staging
git merge restore-evox1ev2
```

The merge must not change any file in staging. Do the same before `main` is merged into `develop`.
