#!/usr/bin/env bash
# Run in an isolated test account with an X11 display and the Flathub runtime remote configured.
set -euo pipefail
bundle=$(realpath "${1:?Pass the tested .flatpak bundle}")
root=$(cd "$(dirname "$0")/../.." && pwd)
version=$(python3 "$root/packaging/release/assets.py" version)
id=org.thecrumbs.CrumbWriter
test "$(basename "$bundle")" = "$(python3 "$root/packaging/release/assets.py" flatpak)"
if flatpak --user info "$id" >/dev/null 2>&1; then
    echo "Use a clean account to test installation and removal." >&2
    exit 1
fi
work=$(mktemp -d "$HOME/crumbwriter-flatpak-test.XXXXXX")
cleanup() {
    flatpak kill "$id" >/dev/null 2>&1 || true
    rm -rf "$work"
}
trap cleanup EXIT

flatpak --user install --noninteractive --bundle "$bundle"
flatpak run "$id" --version | grep -Fx "Crumb Writer $version"
flatpak run --env=QT_QPA_PLATFORM=xcb "$id" --smoke-test
installed=$(flatpak --user info --show-location "$id")
test -s "$installed/files/share/crumbwriter/dictionaries/en_US.dic"
test -s "$installed/files/share/crumbwriter/thesaurus/th_en_US_new.idx"
test -s "$installed/files/share/doc/crumbwriter/third-party/poppler/COPYING"
test -s "$installed/files/share/metainfo/$id.metainfo.xml"

# A second file-manager launch must reach the running instance, with sibling backups accessible.
mkdir "$work/manuscripts"
cd "$work/manuscripts"
first='Capítol u.txt'
second='Capítol dos.txt'
printf '%s\n' 'A manuscript' > "$first"
printf '%s\n' 'Another manuscript' > "$second"
printf '%s\n' 'Núria' > "$first.characters"
flatpak run --env=QT_QPA_PLATFORM=xcb "$id" -- "$PWD/$first" &
editor=$!
wait_for_backup() {
    for ((attempt=0; attempt<60; attempt++)); do
        local backups=("$1".*.bak)
        if [[ -f ${backups[0]} ]]; then cmp "$1" "${backups[0]}"; return; fi
        kill -0 "$editor"
        sleep 1
    done
    echo "Could not open $1 and create its backup." >&2
    return 1
}
wait_for_backup "$first"
timeout 30 flatpak run --env=QT_QPA_PLATFORM=xcb "$id" -- "$PWD/$second"
wait_for_backup "$second"
flatpak kill "$id"
wait "$editor" || true
# A new sandbox after a forced quit can have the same PID as the old one.
third='Capítol tres.txt'
printf '%s\n' 'A third manuscript' > "$third"
flatpak run --env=QT_QPA_PLATFORM=xcb "$id" -- "$PWD/$third" &
editor=$!
wait_for_backup "$third"
flatpak kill "$id"
wait "$editor" || true
settings="$HOME/.var/app/$id/config/crumbwriter/settings.ini"
test -s "$settings"
mkdir "$work/original"
cp -- ./* "$work/original/"
cp -- "$settings" "$work/preferences"

# Model a previous offline download. Import the app, export one older commit with a
# marker, then install the downloaded bundle over it as a writer would.
flatpak --user uninstall --noninteractive "$id"
repo="$work/update-repo"
ostree --repo="$repo" init --mode=archive-z2
flatpak build-import-bundle "$repo" "$bundle"
ref="app/$id/x86_64/stable"
current=$(ostree --repo="$repo" rev-parse "$ref")
ostree --repo="$repo" checkout --user-mode "$current" "$work/earlier"
ostree --repo="$repo" refs --delete "$ref"
touch "$work/earlier/files/earlier-build"
flatpak build-export --timestamp=2000-01-01T00:00:00Z "$repo" "$work/earlier" stable
flatpak --user remote-add --no-gpg-verify crumbwriter-upgrade-test "file://$repo"
flatpak --user install --noninteractive crumbwriter-upgrade-test "$id//stable"
test -f "$(flatpak --user info --show-location "$id")/files/earlier-build"
flatpak --user install --noninteractive --bundle "$bundle"
test "$(flatpak --user info --show-commit "$id")" = "$current"
test ! -e "$(flatpak --user info --show-location "$id")/files/earlier-build"
flatpak run "$id" --version | grep -Fx "Crumb Writer $version"
flatpak --user uninstall --noninteractive "$id"
flatpak --user remote-delete crumbwriter-upgrade-test
for f in "$work/original/"*; do cmp "$f" "$(basename "$f")"; done
cmp "$work/preferences" "$settings"
