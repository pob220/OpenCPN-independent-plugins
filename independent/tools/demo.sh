#!/usr/bin/env bash
# Run only purpose-built Linux test binaries copied into an empty portable tree.
set -euo pipefail
umask 077
base=$(cd -- "$(dirname -- "$0")" && pwd -P)
mode=${1:-core}
wx=32
version="5.14.2 Build 2026-12-24"
folder=independent
case "$mode" in
  release|adapter|legacy) binary=release; folder=independent-preview ;;
  off) binary=off ;;
  both|coexist|core|empty|safe) binary=core ;;
  adapter34) binary=preview; wx=34; version="5.15.0 Build 2026-12-20"; folder=independent-preview ;;
  core34) binary=core34; wx=34; version="5.15.0 Build 2026-12-17" ;;
  *) echo "Choose both, coexist, adapter, core, release, legacy, off, empty, safe, adapter34 or core34" >&2; exit 2 ;;
esac
# Never accept arbitrary executable, home, profile or plugin paths.
cd "$base"
sha256sum --check --quiet SHA256SUMS
dir=$(mktemp -d /tmp/IndependentDemo.XXXXXXXX)
app="$dir/app"
mkdir -p "$dir"/{home,config,cache,data,run,tmp,state} "$app"/{plugins/lib,plugins/bin,plugins/share} "$app/$folder"
cp -rL resources/. "$app/"
cp "bin/$binary" "$app/opencpn"
cp modules/synthetic.xtdt "$app/"
if [[ "$mode" == both || "$mode" == coexist || "$mode" == off || "$mode" == legacy ]]; then
  cp bin/libofflinetides_pi.so "$app/plugins/lib/"
fi
if [[ "$mode" == empty ]]; then mkdir "$app/import"; cp modules/zOfflineTides.ocpnmod "$app/import/"; fi
if [[ "$mode" == adapter* ]]; then
  cp "bin/adapter$wx.so" "$app/plugins/lib/libindependent_host_pi.so"
fi
if [[ "$mode" != empty && "$mode" != legacy && "$mode" != release ]]; then
  cp modules/*.ocpnmod "$app/$folder/"
fi
cat > "$app/opencpn.conf" <<CONFIG
[Settings]
ConfigVersionString=Version $version
OpenGL=0
[PlugIns/libindependent_host_pi.so]
bEnabled=1
[PlugIns/libofflinetides_pi.so]
bEnabled=1
[PlugIns/offlinetides_pi]
settings_schema=1
package_path=$app/synthetic.xtdt
location_source=2
manual_latitude=53
manual_longitude=-3
height_reference=1
forecast_period=1
forecast_year=2026
forecast_month=12
forecast_day=24
[PlugIns/zPosition.ocpnmod]
bEnabled=1
[PlugIns/zOfflineTides.ocpnmod]
bEnabled=1
[Independent]
PreviewDirectory=$app/independent-preview
[Independent/zOfflineTides]
Enabled=1
Path=$app/synthetic.xtdt
Latitude=53.0
Longitude=-3.0
ChartDatum=0
[Independent/zPosition]
Enabled=1
Latitude=53.0
Longitude=-3.0
CONFIG
# Require a fresh, private directory tree, regular local binaries and no links.
[[ "$(realpath "$dir")" == "$dir" && "$(stat -c %a "$dir")" == 700 && -O "$dir" ]]
[[ -z "$(find "$dir" -type l -print -quit)" && -x "$app/opencpn" ]]
[[ ! "$app/opencpn" -ef "$base/bin/$binary" ]]
cmp "bin/$binary" "$app/opencpn"
for f in "$app/$folder/"*.ocpnmod; do
  [[ -e "$f" ]] || continue
  cmp "modules/$(basename "$f")" "$f"
  sha256sum "$f"
done
echo "Isolated test profile $app"
echo "Synthetic data only. Do not use for navigation."
echo "Blue wave: 53, -3, 2026-12-24 09:58 UTC, Chart Datum off. Locator: IO83ma."
legacy_ui=
[[ "$mode" != coexist ]] || legacy_ui=1
details=()
[[ "$mode" != safe ]] || details=(-s)
cd "$app"
# Dedicated X11 or XWayland session, no inherited OpenCPN paths or session bus.
exec env -i PATH=/usr/bin:/bin HOME="$dir/home" USER="$(id -un)" LANG=C.UTF-8 XTIDAL_UI_SMOKE_TEST="$legacy_ui" \
  XDG_CONFIG_HOME="$dir/config" XDG_CACHE_HOME="$dir/cache" XDG_DATA_HOME="$dir/data" \
  XDG_STATE_HOME="$dir/state" XDG_RUNTIME_DIR="$dir/run" TMPDIR="$dir/tmp" \
  XDG_DATA_DIRS="$app:/usr/share" OPENCPN_PLUGIN_DIRS="$app/plugins/lib" \
  OCPN_TEST_HOMEDIR="$app" GDK_BACKEND=x11 DISPLAY="${DISPLAY:?Requires X11 or XWayland}" \
  XAUTHORITY="${XAUTHORITY:-$HOME/.Xauthority}" \
  dbus-run-session -- "$app/opencpn" -p -c "$app" -G "${details[@]}"
