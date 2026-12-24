# Linux qualification report · 24 December 2026

**The same native tide plugin ran across two wxGTK versions through both host paths.** This justifies proposing a small optional backend for review. It does not establish compatibility across CPU architectures, OS runtimes, or future ABI changes.

This report describes the original experiment. File names refer to the local measurement bundle. This repository provides source, test scripts and the results below. It excludes compiled binaries, screenshots, raw logs and tide datasets. The [public build recipe](README.md) uses a different revision of OfflineTides, so rebuilding it will produce a different hash. Compare the same retained module across hosts within each experiment.

## Reproducibility and identity

Production baseline was [OpenCPN 5.14.2](https://github.com/OpenCPN/OpenCPN/releases/tag/Release_5.14.2), tag commit `bd6986a08`. The adapter ran against a local build from unchanged release source. The integrated test and disabled control came from a separate patched copy. The 3.4 tests used development builds. OpenCPN itself therefore also changed between the primary rows. These are Linux x86-64 builds on one Arch machine with shared system libraries. Core build flags reduced compile time and disabled bundled plugins, WebView and the OpenCPN test suite. This was not a test of every official distribution binary.

The retained zOfflineTides binary from the earlier experiment was reused without recompilation, including after the SDK acquired an optional descriptor tail. The harness hashed each activated file from the path reported by the running host. The direct exports and resolved dependency trees in evidence/*.dependencies contain no wxWidgets, GTK or OpenCPN dependency in either guest. zOfflineTides links jsoncpp.so.27, libsodium.so.26, libzstd.so.1 and the usual C/C++ runtime. zPosition links libc.

| Module | SHA-256 at the loaded locations |
| --- | --- |
| zOfflineTides | `c4da6ebbbf5d58c055e888d2ac8e72eff5984820dd1d020504321e8b6ce58624` |
| zPosition | `0332247ffb47ba33f91f8c7f3b74f8b830bfa41a919dfba80c0427f778ab29d4` |

## Compatibility matrix

Each named test has a JSON result and filtered log under evidence. Screenshots show rendered output. All 15 GUI scenarios returned a clean exit. Controls include the actual configuration path. The launcher verifies the source manifest and copied inputs, uses a private portable app tree, separate HOME and XDG paths, private plugin folders, a new session bus, explicit -p and -c and a clean environment. Automation uses a fresh Xvfb server per scenario. No personal charts, tracks or production databases were used.

| OpenCPN | Toolkit | Test | Outcome |
| --- | --- | --- | --- |
| 5.14.2 unchanged | 3.2.12 | release, legacy | Started without plugins and with conventional OfflineTides loading the synthetic package |
| 5.14.2 unchanged | 3.2.12 | adapter, preferences | Both modules ran. Disabled and re-enabled zPosition independently through adapter Preferences |
| 5.14.2 patched | 3.2.12 | core | Both individual modules ran behind the Plugin Manager |
| 5.14.2 patched | 3.2.12 | both, coexist | Three distinct entries, conventional and independent forecasts operating in the same process, plus locator |
| 5.14.2 patched | 3.2.12 | empty | Local import, replace disabled copy, enable, disable, re-enable, uninstall and file deletion |
| 5.14.2 patched | 3.2.12 | recovery | Short descriptor and failed initialization diagnosed, both saved disabled. Valid plugins continued to work |
| 5.14.2 patched | 3.2.12 | pending | Slow test module signalled worker entry, received cancellation during app shutdown and recorded drain before exit |
| 5.14.2 patched | 3.2.12 | real | Real authenticated data, 25 completed forecasts and local display switch |
| 5.14.2 patched | 3.2.12 | safe, off | Safe mode skipped modules. Compiled-out host ignored staged modules and conventional OfflineTides loaded its package |
| 5.15.0 local preview | 3.4.0 | adapter34 | Both modules ran. Existing December 20 development executable, exact source provenance unverified |
| 5.15.0 at 295a3e6b0 | 3.4.0 | core34 | Fresh development build with host and separate route printing compatibility fix. Both modules ran |
| Windows x64 | Pre-transition and 3.4 | Pending | No matched native x64 pair and MSVC environment available. Wine alone is insufficient |
| macOS, other CPUs, other Linux runtimes | Various | Pending | No suitable local pair. See [qualification workflow](MIGRATION.md) |

Two minimal patches were applied separately to the respective clean source files. All 11 resulting files for each target matched their tested source versions exactly. The production integration is included in this source tree. The unrelated wx 3.4 printing fix is separate.

## Prediction and lifecycle evidence

At 53° N, 3° W starting 2026-12-24 09:58 UTC, both CLI hosts produced exactly the reference output on each dataset. The comparison includes source ID, datum phrase, quality, 289 ten-minute samples and eight labelled extrema with Unix timestamps and 17-digit height formatting. See direct-synthetic.txt, wx32-synthetic.txt, wx34-synthetic.txt, direct-real.txt, adapter32.real and adapter34.real. GUI logs independently verify the counts and screenshots show the values. This measures integration fidelity. It does not validate the tidal model for navigation.

- The synthetic .xtdt fixture reports a synthetic developer datum. The first two events displayed by zOfflineTides are HW 13:56 at 9.253 m and LW 19:28 at 1.388 m. Conventional OfflineTides shows 9.25 and 1.39 m respectively in its calendar-day view. See coexist-together.png. These values are test data.
- The real package was global-observation-constrained-v0.9.xtdt, SHA-256 `43cba1a9d594ae2996c5c48dcebb7d09d65b0d83045a580a1fab819d9d22f281`. The unmodified reader reported source 4eab3661a423b356b63fa2d6f45f8b33, model mean sea level and background model only. The package itself is excluded from the demo.
- The loader tests passed twice per toolkit, covering 25 load/predict-or-cancel/join/unload cycles each, ID mismatch, short inputs, bad ABI or failed activation, pre-cancellation, unsupported Chart Datum, out-of-coverage coordinates and wrong file extension. See tests-final.log. An additional real OpenCPN run with both incompatible modules confirmed failure recovery. No deliberate native crash was induced.
- The extracted SDK built independently with CMake and a C compiler, passed its contract test and reproduced the zPosition hash. Native and plain Wasm returned IO83ma, JJ00aa, AA00aa and AR09ax for four points and rejected invalid latitude. See kit.log. This exercises the same calculation with two bindings. It is not a full runtime integration.

## Measurements

Two individual Ninja -j6 Release builds per combination, excluding configure time. The second trial also forced one object to rebuild by moving it aside in a private build tree. This recompiles xtidal_pi.cpp or host.cpp and relinks. All values are milliseconds. See build-times.txt and build-times-repeat.txt.

| Component | wx | Clean runs | Unchanged runs | One object | Shared library bytes |
| --- | --- | ---: | ---: | ---: | ---: |
| OfflineTides | 3.2 | 6147 / 6575 | 5 / 3 | 3245 | 866,968 |
| Independent Host | 3.2 | 3479 / 3597 | 4 / 3 | 3506 | 344,528 |
| OfflineTides | 3.4 | 6286 / 7089 | 5 / 4 | 3468 | 892,344 |
| Independent Host | 3.4 | 3682 / 3761 | 4 / 4 | 3673 | 348,096 |

The adapter built faster from clean sources here and the incremental test was slightly slower. The feature sets differ. Rebuilding the retained guest would invalidate the acceptance experiment, so its original clean build was not retimed. The modules are 442,888 and 15,432 bytes. The local adapter archives are 108,914 and 106,485 bytes for 3.2 and 3.4. The SDK archive is 5,383 bytes. The integrated 5.14.2 executable was 28,212,488 bytes against 27,912,368 with the feature disabled, an increase of 300,120 bytes for these -O0 builds. No conventional release archive was timed.

The CLI measurements in timing.json are 25 fresh invocations each. Times include process startup, input and output, library loading and extra interface checks in the hosted runs. They do not isolate prediction CPU cost.

| Measurement | Median ms | p95 ms |
| --- | ---: | ---: |
| Synthetic direct | 5.300 | 5.758 |
| Synthetic via 3.2 | 21.372 | 24.234 |
| Synthetic via 3.4 | 19.015 | 26.415 |
| Real direct | 8.668 | 10.475 |
| Real via 3.2 | 22.906 | 27.127 |
| Real via 3.4 | 20.581 | 23.245 |
| Module copy, byte comparison and removal on tmpfs | 0.310 | 0.438 |

The integrated manager took approximately 135 ms for import and 134 ms for replacement from simulated trust confirmation until the new file appeared. Each is one observation including injected click delay and 80 ms polling. Full user selection, downloading and archive installation were excluded. During the real GUI run all 25 successful predictions were observed at 40 ms, the polling interval. The worker ran off the UI thread. This is time to observed readiness, not a direct measurement of frame stalls.

| Mode | Launch to welcome ms | Idle RSS KiB | After forecast KiB |
| --- | ---: | ---: | ---: |
| release | 660 | 256692 | — |
| legacy | 577 | 258888 | — |
| off with legacy | 662 | 258644 | — |
| adapter | 660 | 258196 | 261652 |
| core | 658 | 257268 | 260736 |
| both, including opening manager | 660 | 259088 | 278760 |
| coexist, both forecast windows | 661 | 258244 | 264680 |
| real | 660 | 257688 | 263688 |
| adapter34 | 659 | 272768 | 276264 |
| core34 | 655 | 256460 | 259968 |

Each is one run, including staging, manifest checks and polling. RSS includes shared pages. Differences at this resolution cannot establish a startup or memory advantage.

## Maintenance judgement and limits

For this demonstration, two conventional OfflineTides libraries and two wx-specific adapters were built. Both independent libraries remained unchanged across all four host configurations. Under a toolkit-only change affecting N conventional plugins, separate builds may be needed for all N. If all used this interface, one adapter build per affected platform or one integrated host rebuild within OpenCPN could cover them, provided dependencies and services remain compatible. Regression testing, packaging policy, support, runtime upgrades and release qualification still cost time. No labour savings or fleet-wide percentages were measured.

Important gaps include automated updates, rollback, official catalogue integration, installation of adapter tarballs through the GUI, hardware feeds, actual waypoint and cursor interaction, DST, restart persistence of user settings, translated and high-DPI GUIs, uncooperative plugins and production chart workloads. The real data GUI test ran only on integrated 5.14.2. Conventional coverage here is OfflineTides, not the entire catalogue. Keep the option off by default, test matched Windows x64 systems next and expand host services only with a concrete consumer.

## Public source rebuild

For publication, the 5.14.2 host was compiled again from a clean checkout of the integration commit. The two example modules were built from the SDK and [public OfflineTides revision fa6f04e](https://github.com/pob220/offlinetides_pi/tree/fa6f04e8179292814f6f18712f175e992368a5f7) with engine submodule 749c265. The C contract, fixture and reference tests passed. Both wxGTK 3.2.12 and 3.4.0 adapter builds passed lifecycle and synthetic series comparison tests against these same new modules.

The new zOfflineTides module had SHA-256 `0d6a14183492f8290c8885284bbef5034c41e95dfcf7291458fcc6bd93661c92`. Its hash is distinct from the original matrix above. The new integrated 5.14.2 build with wxGTK 3.2.12 loaded this file and zPosition. Five isolated GUI scenarios passed (core, safe, empty, recovery and pending). The forecast produced 289 samples and eight events, and each application exited cleanly. The original 3.4 GUI and real-package tests were not repeated with this new build.
