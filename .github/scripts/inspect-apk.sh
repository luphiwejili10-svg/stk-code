#!/bin/bash
# Prints what is inside the APK and checks native libraries for problems.
APK="$1"
NDK="$2"
READELF="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
W=$(mktemp -d)
echo "=== APK size"; ls -la "$APK"
echo "=== Native libraries in APK"
unzip -l "$APK" | grep -E "lib/.*\.so" || echo "NO NATIVE LIBS FOUND"
unzip -q "$APK" 'lib/*' -d "$W" 2>/dev/null
for f in $(find "$W/lib" -name '*.so'); do
  echo "--- $(basename "$f") ($(dirname "$f" | xargs basename))"
  "$READELF" -d "$f" | grep -E "NEEDED|SONAME" 
  "$READELF" -lW "$f" | grep -E "LOAD" | head -2
done
echo "=== NEEDED libraries not shipped in APK and not common system libs"
SYS="libc.so libm.so libdl.so liblog.so libandroid.so libEGL.so libGLESv1_CM.so libGLESv2.so libGLESv3.so libvulkan.so libz.so libOpenSLES.so libmediandk.so libjnigraphics.so libnativewindow.so libc++_shared.so"
for f in $(find "$W/lib" -name '*.so'); do
  d=$(dirname "$f")
  for n in $("$READELF" -d "$f" | grep NEEDED | sed 's/.*\[\(.*\)\]/\1/'); do
    [ -f "$d/$n" ] && continue
    echo "$SYS" | grep -qw "$n" && continue
    echo "MISSING: $(basename "$f") needs $n"
  done
done
echo "=== lib dir listing for assets check"
unzip -l "$APK" | grep -E "assets/" | head -5
unzip -l "$APK" | tail -1
