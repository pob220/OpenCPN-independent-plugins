#!/usr/bin/env bash
# Assemble dedicated test builds only. Never supply a working installation.
set -euo pipefail
umask 077
: "${RELEASE:?}" "${CORE:?}" "${OFF:?}" "${PREVIEW:?}" "${CORE34:?}"
: "${LEGACY32:?}" "${LEGACY34:?}"
build=$(realpath "$1")  # build-linux.sh output
src=$(realpath "$2")    # clean release source tree
out=$(realpath -m "$3")
mkdir "$out"
mkdir "$out"/{bin,modules,resources}
for name in release core off preview core34; do
  key=${name^^}
  test -x "${!key}"
  cp "${!key}" "$out/bin/$name"
done
cp "$LEGACY32" "$out/bin/libofflinetides_pi.so"
cp "$LEGACY34" "$out/bin/legacy34.so"
for v in 32 34; do
  cp "$build/host$v/libindependent_host_pi.so" "$out/bin/adapter$v.so"
done
cp "$build"/tides/{synthetic.xtdt,zOfflineTides.ocpnmod,zPosition.ocpnmod} "$out/modules/"
(cd "$out/modules" && sha256sum -c "$build/tides/SHA256SUMS")
cp -r "$src"/data/{basemap_shp,filters,gshhs,s57data,sounds,tcdata,ocpn-plugins.xml} "$out/resources/"
cp -r "$src/data/ssfn" "$out/resources/ssfndata"
cp -r "$src/data/svg" "$out/resources/uidata"
cp "$src"/resources/bitmaps/*.{png,svg,xml} "$out/resources/uidata/"
cp independent/tools/demo.sh "$out/"
(cd "$out" && sha256sum bin/* modules/* > SHA256SUMS)
python3 independent/tools/package.py "$out" "$build/kit"
