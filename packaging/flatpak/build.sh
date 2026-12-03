#!/usr/bin/env bash
# Build the checked-out commit with the KDE SDK. Keep both generated downloads outside the source tree.
set -euo pipefail
root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
mkdir -p "${1:?Pass an output directory}"
out=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
id=org.thecrumbs.CrumbWriter
mkdir source
git -C "$root" archive HEAD | tar -xf - -C source
assets=source/packaging/release/assets.py
version=$(python3 "$assets" version)
pkg=$(python3 "$assets" flatpak)
recipe=source/packaging/flatpak
cp "$recipe/$id.json" .
sed -e "s/@VERSION@/$version/g" -e "s/@DATE@/$(git -C "$root" log -1 --format=%cs)/g" \
    "$recipe/$id.metainfo.xml.in" > "$recipe/$id.metainfo.xml"
flatpak-builder --arch=x86_64 --disable-rofiles-fuse --bundle-sources --repo=repo build "$id.json"
flatpak build-bundle --arch=x86_64 --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo \
    repo "$pkg" "$id" stable
# Flatpak Builder records the precise local and downloaded sources used for this commit.
ostree --repo=repo checkout --user-mode --subpath=files "runtime/$id.Sources/x86_64/stable" sources
PYTHONPATH=source/packaging/shared python3 -c 'from pathlib import Path; from source_files import source_index; source_index(Path("sources"))'
source_name="CrumbWriter-$version-Linux-Flatpak-Sources.tar.xz"
tar -cJf "$source_name" sources
mv "$pkg" "$source_name" "$out/"
