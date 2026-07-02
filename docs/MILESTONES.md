# pspsps engine implementation milestones

Status: Milestones 0-8 implemented and headless-verified.

Current pass scope:

- Close the open Milestone 5 asset import steps with checked-in golden
  fixtures: initial scamper sprites and `yard-romp-1` level IR.
- Close the open Milestone 6/7 vertical-slice steps with host-tested gameplay
  state, render commands, player control, fidelity tier switching, and shell
  flow.
- Keep validation headless-only; do not launch DuckStation during this pass.

Result: completed.

Latest headless verification:

```sh
./scripts/build-all.sh
```

Passed:

- Host CTest suite: `p3_unit_tests` and `assetc_initial_sprites`.
- Docker PS1 build: `build-ps1/pspsps.exe` at 26 KB.
- Docker CD image generation: `pspsps.bin` and `pspsps.cue`.
- Artifact validator: executable/image layout, PS1 runtime symbols, and
  text/data/bss budget.
- Latest PS1 ELF size: text 22632, data 20, bss 4672, total 27324 bytes.

DuckStation was not launched.

Policy:

- Make a git commit for every plan document, ported skill, and implementation
  slice.
- Do not launch DuckStation while Johnny headless testing is active on this
  machine.
- Prefer Docker/headless validation until emulator access is explicitly clear.
- Keep each step small enough to review by diff.

## Milestone 0: Planning Baseline

Done:

- Repository initialized.
- Design document committed.
- Headless-only testing constraint committed.
- Scamper asset and sprite import strategy committed.
- Title/menu/save/high-score/attract shell requirements committed.

Verification:

```sh
git log --oneline
```

## Milestone 1: Knowledge Port

Goal: bring the Johnny PS1 process knowledge into this repo before copying
patterns from memory.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 1.1 | `.claude/skills/ps1-headless-docker-workflow.md` | Readable skill doc; no DuckStation gate | `skills: add headless docker workflow` |
| 1.2 | `.claude/skills/ps1-build-and-cd-image.md` | Build/CD commands mapped to pspsps names | `skills: add ps1 build workflow` |
| 1.3 | `.claude/skills/ps1-memory-and-debugging.md` | Memory/debug rules captured | `skills: add ps1 memory debugging workflow` |
| 1.4 | `.claude/skills/ps1-shell-storage.md` | Memory card/menu/attract lessons captured | `skills: add shell storage workflow` |

## Milestone 2: Host Core Skeleton

Goal: create a host-buildable C99 core with deterministic input, shell states,
scores, storage fake, and tests.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 2.1 | Root `CMakeLists.txt`; `src/core` library; `tests/unit` executable | `cmake -S . -B build-host && cmake --build build-host` | `build: add host cmake skeleton` |
| 2.2 | `p3_input` button masks and edge tracking | Unit test passes | `core: add deterministic input state` |
| 2.3 | `p3_shell` title/menu/gameplay/attract state machine | 30-second idle and exit tests pass | `core: add shell state machine` |
| 2.4 | `p3_scores` fixed high-score table | Sort/tie tests pass | `core: add high score table` |
| 2.5 | `p3_save` versioned save encode/decode with CRC | Roundtrip/corrupt tests pass | `core: add save serialization` |
| 2.6 | Host fake storage and shell save/load statuses | No-save/corrupt/fail tests pass | `host: add storage fake tests` |

## Milestone 3: Headless Build Scripts

Goal: make the host-only path repeatable from scripts.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 3.1 | `scripts/run-host-tests.sh` | Runs CMake build and `ctest` | `scripts: add host test runner` |
| 3.2 | `config/ps1/Dockerfile.ps1` | Dockerfile lint-by-build when Docker available | `build: add ps1 dockerfile` |
| 3.3 | `scripts/build-docker-image.sh` | Builds named image when Docker available | `scripts: add docker image build` |
| 3.4 | `scripts/validate-artifacts.sh` | Checks expected outputs without emulator | `scripts: add artifact validation` |

## Milestone 4: PS1 Toolchain Skeleton

Goal: build a tiny PS1 executable and CD image in Docker, still without emulator
launch.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 4.1 | `src/ps1/main.c` tiny program | PS1 build compiles in Docker | `ps1: add tiny entry point` |
| 4.2 | PS1 CMake configuration | `scripts/build-ps1.sh clean` | `build: add ps1 cmake target` |
| 4.3 | `SYSTEM.CNF` and `cd_layout.xml` | `scripts/make-cd-image.sh` creates cue/bin | `ps1: add cd image layout` |
| 4.4 | Artifact validator checks exe/map/cue/bin sizes and names | `scripts/validate-artifacts.sh` | `scripts: validate ps1 artifacts` |

## Milestone 5: Scamper Asset Import

Goal: convert the most useful scamper content into PS1-ready intermediate
fixtures.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 5.1 | `tools/assetc` scaffold | Help text runs | `tools: scaffold asset compiler` |
| 5.2 | Parse/export scamper sprite registry fixture | Sprite count/frame tests pass | `tools: import scamper sprite registry` |
| 5.3 | Convert Munchii/prickle/steak/swooper glyph frames to indexed sprites | Palette/size budget tests pass | `tools: convert initial scamper sprites` |
| 5.4 | Parse `yard-romp-1.lvl` into pspsps level IR | Level parser tests pass | `tools: import scamper level fixture` |

## Milestone 6: Render Commands

Goal: generate deterministic render commands on host before PS1 GPU work.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 6.1 | `p3_render_list` command buffer | Unit test covers capacity/failure | `core: add render command list` |
| 6.2 | Shell emits title/menu/high-score render commands | Render-list hash tests pass | `core: render shell screens` |
| 6.3 | Tiny gameplay scene emits HUD/tile/sprite commands | Replay hash tests pass | `core: render tiny scene commands` |

## Milestone 7: Vertical Slice

Goal: one tiny playable scene, fully headless-testable, ready for later manual
emulator/hardware review.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 7.1 | D-pad/Cross player controller | Replay tests pass | `core: add player controller` |
| 7.2 | Fidelity tier switching changes render assets only | State hash unchanged across tiers | `core: add fidelity tier switching` |
| 7.3 | Title -> menu -> game -> pause -> title loop | Shell replay passes | `core: wire vertical slice shell flow` |
| 7.4 | Full headless validation script | `scripts/build-all.sh` without emulator | `scripts: add full headless validation` |

## Milestone 8: Real PS1 Runtime Binding

Goal: make the host-tested shell/gameplay slice execute as a real PS1 runtime
without launching an emulator.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 8.1 | PS1 target links `pspsps_core` instead of only `p3_version` | `./scripts/build-ps1.sh clean` | `ps1: link shared core` |
| 8.2 | Primitive-only PS1 renderer consumes `P3RenderList` | PS1 build produces 24 KB exe; no `FntLoad` path | `ps1: render shell command lists` |
| 8.3 | Timer/SIO SPI controller adapter feeds `P3Input` | PS1 build produces 26 KB exe | `ps1: add controller input loop` |
| 8.4 | Artifact validator checks PS1 runtime symbols and ELF size budget | `./scripts/validate-artifacts.sh` | `scripts: validate ps1 runtime symbols` |
| 8.5 | Runtime render/input lessons captured as a repo skill | Skill doc committed | `skills: add ps1 runtime workflow` |

Implemented runtime behavior:

- Boot initializes the PS1 GPU and renders the real shell title/menu command
  lists through double-buffered ordering tables.
- Text is drawn with a primitive block font, avoiding the Johnny `FntLoad`
  CD-boot risk.
- Cross/Start/Circle/D-pad are mapped from PS1 pad state into core `P3Input`
  edges via the SPI controller poller.
- Gameplay, pause, and title/menu transitions now run from the same core state
  used by host replay tests.
