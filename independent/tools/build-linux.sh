#!/usr/bin/env bash
# Run from the source tree containing this directory.
# Usage: build-linux.sh NEW_OUTPUT_DIR /path/to/offlinetides /path/to/5.14.2/include
set -euo pipefail
umask 077
out=$(realpath -m "$1")
tides=$(realpath "$2")
api32=$(realpath "$3")
api34=$(realpath "${API34:-include}")
: "${WX32:?Set WX32 to the 3.2 wx-config executable}"
: "${WX34:?Set WX34 to the 3.4 wx-config executable}"
mkdir "$out"
sandbox=$(mktemp -d /tmp/IndependentBuild.XXXXXXXX)
mkdir "$sandbox"/{home,config,cache,data,run,plugins}
export HOME="$sandbox/home" XDG_CONFIG_HOME="$sandbox/config" XDG_CACHE_HOME="$sandbox/cache"
export XDG_DATA_HOME="$sandbox/data" XDG_RUNTIME_DIR="$sandbox/run"
export OPENCPN_PLUGIN_DIRS="$sandbox/plugins" OCPN_TEST_HOMEDIR="$sandbox/config"
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
build() {
  local source=$1 directory=$2
  shift 2
  cmake -S "$source" -B "$directory" -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
  cmake --build "$directory" -j6
  ctest --test-dir "$directory" --output-on-failure
}
build independent/sdk "$out/sdk"
cmake --install "$out/sdk" --prefix "$out/kit"
build independent/zOfflineTides "$out/tides" -DTIDES="$tides"
cp "$out/sdk/zPosition.ocpnmod" "$out/tides/"
(cd "$out/tides" && sha256sum *.ocpnmod > SHA256SUMS)
for module in "$out"/tides/*.ocpnmod; do
  nm -D --defined-only "$module"
  ldd "$module" > "$module.dependencies"
  if grep -Ei 'wx_|gtk|opencpn|not found' "$module.dependencies"; then exit 1; fi
done
for v in 32 34; do
  wx=WX$v
  api=api$v
  build independent/host "$out/host$v" -DwxWidgets_CONFIG_EXECUTABLE="${!wx}" \
      -DOPENCPN_API_DIR="${!api}" -DTIDE_TEST_DIR="$out/tides"
  (cd "$out/tides" && sha256sum -c SHA256SUMS)
done
if [[ -n "${TIDE_REAL:-}" ]]; then
  python3 independent/tools/measure.py "$out/tides" "$out/host32" "$out/host34" "$TIDE_REAL"
fi
