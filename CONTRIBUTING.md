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
