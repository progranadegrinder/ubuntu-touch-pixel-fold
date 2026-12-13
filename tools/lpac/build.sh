#!/bin/bash
# Build lpac for arm64 with the gbinder_aidl APDU driver (eSIM over the AIDL
# radio HAL, android.hardware.radio.sim.IRadioSim) for Ubuntu Touch on Halium.
#
# Usage: bash build.sh          -> out/ (lpac + driver/ plug-ins)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
LPAC_COMMIT=2b8cfbc          # estkme-group/lpac main, tested with this driver
WORK="$HERE/work"

# A cancelled build can leave root-owned files from the container: clean up as root there.
docker run --rm -v "$HERE":/h ubuntu:24.04 rm -rf /h/work /h/out
git clone -q https://github.com/estkme-group/lpac.git "$WORK/lpac"
git -C "$WORK/lpac" checkout -q "$LPAC_COMMIT"

cp "$HERE/gbinder_aidl.c" "$WORK/lpac/driver/apdu/gbinder_aidl.c"
cat >> "$WORK/lpac/driver/CMakeLists.txt" <<'EOF'

# felix: eSIM over the AIDL radio HAL (Android 13+ vendors, libhybris)
option(LPAC_WITH_APDU_GBINDER_AIDL "Build APDU gbinder AIDL backend (IRadioSim)" OFF)
if(LPAC_WITH_APDU_GBINDER_AIDL)
    add_library(driver_apdu_gbinder_aidl SHARED ${CMAKE_CURRENT_SOURCE_DIR}/apdu/gbinder_aidl.c)
    target_link_libraries(driver_apdu_gbinder_aidl PRIVATE euicc euicc-drivers lpac-utils)
    set_target_properties(driver_apdu_gbinder_aidl PROPERTIES PREFIX "")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GBINDER_AIDL REQUIRED IMPORTED_TARGET libgbinder)
    pkg_check_modules(GLIB_AIDL REQUIRED IMPORTED_TARGET glib-2.0)
    target_link_libraries(driver_apdu_gbinder_aidl PRIVATE PkgConfig::GBINDER_AIDL PkgConfig::GLIB_AIDL)
    install(TARGETS driver_apdu_gbinder_aidl LIBRARY DESTINATION ${DRIVER_INSTALL_PATH})
endif()
EOF

docker run --rm --platform linux/arm64 -u 0 -v "$WORK/lpac":/src -w /src ubuntu:24.04 bash -c '
  set -e
  trap "chown -R '"$(id -u):$(id -g)"' /src" EXIT
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends build-essential cmake pkg-config git ca-certificates \
      libcurl4-openssl-dev libglib2.0-dev >/dev/null
  # libglibutil and libgbinder (Sailfish OS / UBports) are not in the Ubuntu
  # archive: build them for the headers and link-time libraries. On the phone
  # lpac uses the ones oFono already uses.
  for repo in sailfishos/libglibutil mer-hybris/libgbinder; do
    git clone -q --depth=1 https://github.com/$repo.git /tmp/$(basename $repo)
    make -s -C /tmp/$(basename $repo) LIBDIR=/usr/lib/aarch64-linux-gnu release pkgconfig >/dev/null
    make -s -C /tmp/$(basename $repo) LIBDIR=/usr/lib/aarch64-linux-gnu install install-dev >/dev/null
  done
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
      -DLPAC_WITH_APDU_PCSC=OFF -DLPAC_WITH_APDU_GBINDER=ON -DLPAC_WITH_APDU_GBINDER_AIDL=ON
  cmake --build build -j"$(nproc)"
'
# lpac and its driver plug-ins (lpac looks for them in driver/ next to its runpath)
mkdir -p "$HERE/out/driver"
find "$WORK/lpac/build" -type f -name lpac -perm -u+x -exec cp {} "$HERE/out/" \;
find "$WORK/lpac/build" -type f \( -name 'driver_*.so' -o -name 'lib*.so*' \) -exec cp {} "$HERE/out/driver/" \;
echo "Built:"; find "$HERE/out" -type f | sort
