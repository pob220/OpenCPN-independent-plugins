#!/usr/bin/env bash
# Stage only the integrated Linux demo, from dedicated build directories.
set -euo pipefail
umask 077
if [[ $# != 4 ]]; then
  echo "Usage: $0 CORE_BUILD SDK_BUILD TIDES_BUILD NEW_DEMO_DIR" >&2
  exit 2
fi
src=$(cd "$(dirname "$0")/../.." && pwd -P)
core=$(realpath "$1")
sdk=$(realpath "$2")
tides=$(realpath "$3")
out=$(realpath -m "$4")
grep -qx 'OCPN_USE_INDEPENDENT_PLUGINS:BOOL=ON' "$core/CMakeCache.txt" || {
  echo 'Enable OCPN_USE_INDEPENDENT_PLUGINS in the test build.' >&2
  exit 1
}
test -x "$core/opencpn"
test -f "$sdk/zPosition.ocpnmod"
test -f "$tides/zOfflineTides.ocpnmod"
test -f "$tides/synthetic.xtdt"
mkdir "$out"
mkdir "$out"/{bin,modules,resources}
cp "$core/opencpn" "$out/bin/core"
cp "$sdk/zPosition.ocpnmod" "$tides"/{zOfflineTides.ocpnmod,synthetic.xtdt} "$out/modules/"
cp -r "$src"/data/{basemap_shp,filters,gshhs,s57data,sounds,tcdata,ocpn-plugins.xml} "$out/resources/"
cp -r "$src/data/ssfn" "$out/resources/ssfndata"
cp -r "$src/data/svg" "$out/resources/uidata"
cp "$src"/resources/bitmaps/*.{png,svg,xml} "$out/resources/uidata/"
cp "$src/independent/tools/demo.sh" "$out/"
version=$(awk -F'"' '/^#define PACKAGE_VERSION / {print $2}' "$core/include/config.h")
date=$(awk -F'"' '/^#define VERSION_DATE / {print $2}' "$core/include/config.h")
[[ "$version" == 5.14.2 && "$date" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]]
sed -i "s/^version=.*/version=\"$version Build $date\"/" "$out/demo.sh"
(cd "$out" && sha256sum bin/* modules/* > SHA256SUMS)
echo "Run $out/demo.sh core for the integrated test. Other supported modes are safe and empty."
