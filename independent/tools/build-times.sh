#!/usr/bin/env bash
# Run in an isolated test environment. LEGACY is a separate scratch clone with submodules.
set -eu
: "${LEGACY:?Scratch checkout required}" "${WX32:?}" "${WX34:?}" "${API32:?}" "${API34:?}"
work=$(mktemp -d)
for version in 32 34; do
  wx=WX$version
  api=API$version
  for target in offlinetides_pi independent_host_pi; do
    src=$LEGACY
    if [[ "$target" == independent_host_pi ]]; then src=independent/host; fi
    build=$work/$target$version
    cmake -S "$src" -B "$build" -G Ninja -DwxWidgets_CONFIG_EXECUTABLE="${!wx}" \
      -DOPENCPN_API_DIR="${!api}" -DXTIDAL_STANDALONE_API=ON \
      -DCMAKE_BUILD_TYPE=Release > "$build.configure" 2>&1
    for kind in clean unchanged incremental; do
      if [[ $kind == incremental ]]; then
        object=src/xtidal_pi.cpp.o
        if [[ $target == independent_host_pi ]]; then object=host.cpp.o; fi
        mv "$build/CMakeFiles/$target.dir/$object" "$build/recompile.o.saved"
      fi
      printf "%s wx%s %s " "$target" "$version" "$kind"
      time_start=$(date +%s%N)
      ninja -C "$build" -j6 "$target" > "$build.$kind" 2>&1
      echo "$(( ($(date +%s%N) - time_start) / 1000000 )) ms"
    done
  done
done
