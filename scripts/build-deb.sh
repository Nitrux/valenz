#!/usr/bin/env bash

# SPDX-License-Identifier: BSD-3-Clause
# Copyright 2026 <Nitrux Latinoamericana S.C. <hello@nxos.org>>

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"
PACKAGE_VERSION="${PACKAGE_VERSION:?PACKAGE_VERSION must be supplied by CI}"
TARGET_ARCH="${TARGET_ARCH:-$(dpkg --print-architecture)}"

source_dir="$repo_root"

#--  MauiKit software must be built with CMake and ECM; never use Meson.

build_dir="$repo_root/build"
cmake_dir="$build_dir/cmake"
stage_dir="$build_dir/package"
rm -rf "$cmake_dir" "$stage_dir"
mkdir -p "$build_dir"

cmake_args=(
    -DCMAKE_INSTALL_PREFIX=/usr
    -DCMAKE_BUILD_TYPE=Release
)
if [ "$(dpkg-architecture -qDEB_HOST_ARCH)" = "amd64" ]; then
    cmake_args+=(-DCMAKE_CXX_FLAGS=-march=x86-64-v3)
fi

cmake -S "$source_dir" -B "$cmake_dir" "${cmake_args[@]}"
cmake --build "$cmake_dir" --parallel "$(nproc)"
DESTDIR="$stage_dir" cmake --install "$cmake_dir"

icu_package="libicu$(pkg-config --modversion icu-i18n | cut -d. -f1)"

mkdir -p "$stage_dir/DEBIAN"
cat > "$stage_dir/DEBIAN/control" <<CONTROL
Package: valenz
Version: ${PACKAGE_VERSION}
Section: utils
Priority: optional
Architecture: ${TARGET_ARCH}
Maintainer: uri_herrera@nxos.org
Provides: valenz
Depends: ${icu_package},libkf6configcore6,libkf6coreaddons6,libkf6i18n6,libqt6core6t64,libqt6dbus6,libqt6gui6,libqt6network6,libqt6qml6,libqt6quick6,libqt6quickcontrols2-6,fonts-nitrux-desktop,hyprland,layer-shell-qt,v4l-utils,libkf6bluezqt6,libkf6colorscheme6,libqt6svg6,mauikit (>= 4.0.5),mauikit-calendar (>= 4.0.5),mauikit-system (>= 4.0.5),qml6-module-org-kde-bluezqt,qml6-module-qtquick,qml6-module-qtquick-controls,qml6-module-qtquick-layouts,qml6-module-qtquick-effects,qml6-module-qtquick-window,toma
Description: valenz
 valenz
CONTROL

dpkg-deb --build --root-owner-group "$stage_dir" "$build_dir/valenz_${PACKAGE_VERSION}_${TARGET_ARCH}.deb"
