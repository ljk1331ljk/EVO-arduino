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
