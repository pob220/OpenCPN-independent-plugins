# Build and try the Independent Plugin Host

This is the Linux development demonstration. Start from the root of this repository. The host changes are already included in OpenCPN 5.14.2. Use a fresh checkout, separate build directories and a test account or disposable environment. Do not install the binaries into a working navigation setup.

## 1. Build the application

Use the usual Linux OpenCPN development dependencies, a C++20 compiler, CMake 3.20 or newer, Ninja, Git, pkg-config, wxGTK 3.2 with wx-config, jsoncpp, libsodium and zstd. The launcher uses Bash, GNU coreutils, D-Bus and X11 or XWayland. If you already built OpenCPN using the [short instructions](../README.md), keep that build and set `core="$PWD/build-host"` after creating the temporary workspace below. Otherwise use this reduced configuration for the experiment.

```bash
work=$(mktemp -d)
core="$work/core"
wx=$(command -v wx-config)
"$wx" --version
# If multiple wx versions are installed, set wx to the 3.2 wx-config path.
cmake -S . -B "$core" -G Ninja \
  -DOCPN_USE_INDEPENDENT_PLUGINS=ON \
  -DwxWidgets_CONFIG_EXECUTABLE="$wx" \
  -DSKIP_PLUGINS=ON -DOCPN_BUILD_TEST=OFF -DOCPN_USE_WEBVIEW=OFF \
  -DOCPN_BUNDLE_GSHHS=OFF -DOCPN_USE_BUNDLED_LIBS=lz4 \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE='-O0 -DNDEBUG' \
  -DCMAKE_INSTALL_PREFIX="$work/prefix" -DCMAKE_SKIP_RPATH=ON
cmake --build "$core" --target opencpn --parallel 4
```

Keep the same shell for the rest of the steps. The build used for the public source check was on Arch Linux. If the generated Ninja file lists nonexistent Debian multiarch library paths on Arch, adjust those paths **only in the temporary build** before building. The test machine used `sed -i 's|/usr/lib/x86_64-linux-gnu/lib|/usr/lib/lib|g' "$core/build.ninja"`. The runtime libraries must be discoverable without a custom LD_LIBRARY_PATH.

## 2. Build two independent modules

zPosition requires only C and CMake. zOfflineTides compiles the engine directly from the public [OfflineTides sources](https://github.com/pob220/offlinetides_pi/tree/fa6f04e8179292814f6f18712f175e992368a5f7). The fixture test generates a synthetic .xtdt package.

```bash
git clone https://github.com/pob220/offlinetides_pi.git "$work/tides-src"
git -C "$work/tides-src" checkout --detach fa6f04e8179292814f6f18712f175e992368a5f7
git -C "$work/tides-src" submodule update --init third_party/environmental-grib-generator

cmake -S independent/sdk -B "$work/sdk" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/sdk"
ctest --test-dir "$work/sdk" --output-on-failure
cmake -S independent/zOfflineTides -B "$work/tides" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DTIDES="$work/tides-src"
cmake --build "$work/tides" --parallel 4
ctest --test-dir "$work/tides" --output-on-failure
```

To create a self-contained SDK source kit for a plugin author, run `cmake --install "$work/sdk" --prefix "$work/kit"`.

## 3. Run a private copy

```bash
independent/tools/stage-core.sh "$core" "$work/sdk" "$work/tides" "$work/demo"
"$work/demo/demo.sh" core
```

The launcher checks hashes, creates a new temporary home, configuration, plugin and data directories and starts the copy in portable mode with a private D-Bus session. Each launch starts fresh and prints its path. Native plugins still have normal process permissions. Test only code you trust.

- Open **Options → Plugins** to see zOfflineTides and zPosition listed separately.
- Click the **blue wave** for zOfflineTides. Keep 53 and -3, enter **2026-12-24 09:58** UTC, leave Chart Datum unchecked and predict 48 hours. The synthetic fixture should show HW at 13:56 and LW at 19:28 UTC.
- Click the **green crosshair** and calculate. Expect **IO83ma**.
- Run `"$work/demo/demo.sh" empty` to try importing the module from the printed app/import folder. To test replacement, disable the module first. Use `safe` to check safe mode.

## 4. Optional adapter and tests

The conventional adapter needs the same wxWidgets build and OpenCPN API headers as the application that will load it. These commands target this checkout's API. The tests exercise both services, compare predictions with direct calls into the original engine and test cancellation, failed initialization and unloading.

```bash
cp "$work/sdk/zPosition.ocpnmod" "$work/tides/"
cmake -S independent/host -B "$work/adapter" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DwxWidgets_CONFIG_EXECUTABLE="$wx" \
  -DOPENCPN_API_DIR="$PWD/include" -DTIDE_TEST_DIR="$work/tides"
cmake --build "$work/adapter" --parallel 4
ctest --test-dir "$work/adapter" --output-on-failure
```

Use a separate unmodified test application to try the conventional adapter. See the [migration guide](MIGRATION.md). Keep its `independent-preview` modules separate from the integrated host's `independent` directory.

For automated GUI checks, install Xvfb, Xlib and XTest development files, Python 3 and ImageMagick, then run the following from the repository root.

```bash
python3 independent/tests/gui.py "$work/demo" "$work/results" core safe empty recovery pending
```

The harness creates its own X server for each run. It uses English GTK geometry at 1440×1000. Other themes or DPI settings may need different click positions. Check screenshots if a run fails.

The other scripts in [tools](tools) support the larger two-version [experiment](results.md). To reproduce that comparison, obtain matching 3.2 and 3.4 wx-config executables and the [development API](https://github.com/OpenCPN/OpenCPN/tree/295a3e6b0ae3bc9a1b1411ec2cc4d2ae081ad18c/include). Set WX32, WX34 and API34 to those absolute paths, then run `independent/tools/build-linux.sh "$work/matrix" "$work/tides-src" "$PWD/include"`. It builds the modules once and checks their hashes after each host run. The 3.4 core comparison uses a separate upstream development checkout, its [own patch](patches/OpenCPN-295a3e6b0.patch) and, if needed, the [separate printing fix](tools/compat/wx34-print.patch). The full matrix assembly and verification scripts require additional control builds. They are unnecessary for the core demonstration above.
