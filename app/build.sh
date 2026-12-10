#!/bin/bash
# Build Shed Heater app (no Gradle / Android Studio) - Android build-tools 35 + platform 35.
# v1.3: assets/ (three.js + heater3d.js for the 3D heater) is packed into the APK.
# v2.0: no assets any more (the 3D view is retired) - assets/ is only packed if it exists.
#   Nov 17 2026 build: build-tools aapt2 2.19 / d8 (r8 8.7.18) / apksig 8.7.3 from Google's Maven,
#   android.jar = Robolectric's android-all 14 (API 34) - same API level the app targets.
#   SDK=<folder with build-tools/ and platform/>  KS=<signing folder>  ./build.sh
# Signing key lives in the signing folder; keep using the SAME key or the phone won't
# install an update over the old app (you'd have to uninstall first).
set -e
cd "$(dirname "$0")"
SDK=${SDK:-/home/claude/asdk}; BT=$SDK/build-tools; JAR=$SDK/platform/android.jar
KS=${KS:-../signing}
VER=$(sed -n 's/.*android:versionName="\([^"]*\)".*/\1/p' AndroidManifest.xml)
rm -rf build && mkdir -p build/gen build/classes
"$BT/aapt2" compile --dir res -o build/res.zip
ASSETS=(); [ -d assets ] && ASSETS=(-A assets)
"$BT/aapt2" link -I "$JAR" --manifest AndroidManifest.xml --java build/gen "${ASSETS[@]}" -o build/base.apk build/res.zip
javac -nowarn -Xlint:-options --release 11 -classpath "$JAR" -d build/classes $(find src build/gen -name '*.java')
"$BT/d8" --release --min-api 26 --lib "$JAR" --output build $(find build/classes -name '*.class')
cp build/base.apk build/unsigned.apk && (cd build && zip -q -X unsigned.apk classes.dex)
"$BT/zipalign" -f -p 4 build/unsigned.apk build/aligned.apk
"$BT/apksigner" sign --ks "$KS/shedheater.jks" --ks-key-alias shedheater --ks-pass "file:$KS/keystore_password.txt" \
    --out "ShedHeater_v$VER.apk" build/aligned.apk
"$BT/apksigner" verify "ShedHeater_v$VER.apk" && echo "built ShedHeater_v$VER.apk ($(stat -c %s "ShedHeater_v$VER.apk") bytes)"
