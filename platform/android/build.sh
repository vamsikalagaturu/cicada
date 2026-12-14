#!/usr/bin/env bash
# Builds libcicada.so for arm64-v8a and x86_64 (the emulator) and packages one APK, without Gradle: debuggable and
# debug-signed, or with CICADA_RELEASE=1 signed with the release key (CICADA_KEYSTORE and CICADA_KEYSTORE_PASS, by
# default the files in ~/.config/cicada).
# Output: $CICADA_ANDROID_OUT/out/cicada.apk (default ~/.cache/cicada/android, which also keeps the debug signing
# key: a new key would stop the APK installing over an older one).
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
ROOT=${CICADA_ANDROID_OUT:-$HOME/.cache/cicada/android}
SDK=${ANDROID_HOME:-$HOME/Android/Sdk}
NDK=${ANDROID_NDK:-$SDK/ndk/28.2.13676358}
BT=$SDK/build-tools/36.1.0
ANDROID_JAR=$SDK/platforms/android-36.1/android.jar
TC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
# 31: AlarmManager.canScheduleExactAlarms; 35+ targets enforce edge-to-edge, which raylib's fixed framebuffer cannot follow
MIN_API=31
TARGET_API=34
ABIS=${ABIS:-"arm64-v8a x86_64"}
VERSION=$(sed -n 's/^project(cicada VERSION \([0-9.]*\).*/\1/p' "$REPO/CMakeLists.txt")

step() { printf '\n== %s\n' "$*"; }
for tool in "$BT/aapt2" "$BT/d8" "$BT/zipalign" "$BT/apksigner" "$ANDROID_JAR" "$TC/clang"; do
    [ -e "$tool" ] || { echo "missing: $tool" >&2; exit 1; }
done
mkdir -p "$ROOT"

for ABI in $ABIS; do
    step "libcicada.so ($ABI)"
    cmake -S "$HERE" -B "$ROOT/build-$ABI" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-$MIN_API -DCMAKE_BUILD_TYPE=Release -DCICADA_VERSION=$VERSION >/dev/null
    cmake --build "$ROOT/build-$ABI" --target cicada -j"$(nproc)"
done

step "dex"
APK=$ROOT/apk
mkdir -p "$APK/classes" "$APK/dex" "$APK/gen"
"$BT/aapt2" compile --dir "$HERE/res" -o "$APK/res.zip"
IFS=. read -r V_MAJOR V_MINOR V_PATCH <<<"$VERSION"
DEBUG_MODE=--debug-mode
[ -z "${CICADA_RELEASE:-}" ] || DEBUG_MODE=
"$BT/aapt2" link -o "$APK/unsigned.apk" -I "$ANDROID_JAR" --manifest "$HERE/AndroidManifest.xml" -R "$APK/res.zip" \
    --java "$APK/gen" --min-sdk-version $MIN_API --target-sdk-version $TARGET_API $DEBUG_MODE --auto-add-overlay \
    --version-name "$VERSION" --version-code $((V_MAJOR * 10000 + V_MINOR * 100 + V_PATCH))
javac -nowarn --release 11 -Xlint:-options -cp "$ANDROID_JAR" -d "$APK/classes" \
    $(find "$HERE/java" "$APK/gen" -name '*.java')
"$BT/d8" --release --min-api $MIN_API --lib "$ANDROID_JAR" --output "$APK/dex" $(find "$APK/classes" -name '*.class')

step "package"
cp "$APK/dex/classes.dex" "$APK/classes.dex"
for ABI in $ABIS; do
    mkdir -p "$APK/lib/$ABI"
    "$TC/llvm-strip" --strip-unneeded -o "$APK/lib/$ABI/libcicada.so" "$ROOT/build-$ABI/libcicada.so"
done
(cd "$APK" && zip -q -r unsigned.apk classes.dex lib)
"$BT/zipalign" -P 16 -f 4 "$APK/unsigned.apk" "$APK/aligned.apk"

mkdir -p "$ROOT/out"
if [ -n "${CICADA_RELEASE:-}" ]; then
    # every release must be signed with this key, or phones refuse the update
    KS=${CICADA_KEYSTORE:-$HOME/.config/cicada/release.keystore}
    PASS=${CICADA_KEYSTORE_PASS:-$(cat "$HOME/.config/cicada/release.pass")}
    "$BT/apksigner" sign --ks "$KS" --ks-pass "pass:$PASS" --key-pass "pass:$PASS" --ks-key-alias cicada \
        --out "$ROOT/out/cicada.apk" "$APK/aligned.apk"
else
    KS=$ROOT/debug.keystore
    [ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storepass android -keypass android -alias androiddebugkey \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" >/dev/null 2>&1
    "$BT/apksigner" sign --ks "$KS" --ks-pass pass:android --key-pass pass:android --ks-key-alias androiddebugkey \
        --out "$ROOT/out/cicada.apk" "$APK/aligned.apk"
fi
ls -l "$ROOT/out/cicada.apk"
