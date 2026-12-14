#!/usr/bin/env bash
# Publishes the version in CMakeLists.txt's project() as GitHub release vX.Y.Z of vamsikalagaturu/cicada: release
# builds for Linux and Android, the tag on the commit built, the assets cicada-linux-x86_64 and cicada.apk, and the
# version's section of CHANGELOG.md as its notes. .github/workflows/release.yml runs it on main; by hand, only on a
# clean main that is pushed.
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
VERSION=$(sed -n 's/^project(cicada VERSION \([0-9.]*\).*/\1/p' "$REPO/CMakeLists.txt")
TAG=v$VERSION

[ -z "$(git -C "$REPO" status --porcelain --untracked-files=no)" ] || { echo "commit first: the release is built from HEAD" >&2; exit 1; }
gh release view "$TAG" -R vamsikalagaturu/cicada >/dev/null 2>&1 && { echo "$TAG exists; raise project() VERSION" >&2; exit 1; }
NOTES=$(awk -v v="$VERSION" 'index($0, "## [" v "]") == 1 { on = 1; next } on && /^## \[/ { exit } on' "$REPO/CHANGELOG.md")
[ -n "$(printf %s "$NOTES" | tr -d '[:space:]')" ] || { echo "CHANGELOG.md has no section for $VERSION" >&2; exit 1; }

"$HERE/fetch.sh"
OUT=$(mktemp -d)
cmake -S "$REPO" -B "$OUT/linux" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$OUT/linux" --target cicada
cp "$OUT/linux/cicada" "$OUT/cicada-linux-$(uname -m)"
CICADA_RELEASE=1 "$HERE/android/build.sh"
cp "${CICADA_ANDROID_OUT:-$HOME/.cache/cicada/android}/out/cicada.apk" "$OUT/cicada.apk"
printf '%s\n' "$NOTES" > "$OUT/notes.md"
gh release create "$TAG" -R vamsikalagaturu/cicada --target "$(git -C "$REPO" rev-parse HEAD)" --title "cicada $VERSION" \
    --notes-file "$OUT/notes.md" "$OUT/cicada-linux-$(uname -m)" "$OUT/cicada.apk"
echo "released $TAG"
