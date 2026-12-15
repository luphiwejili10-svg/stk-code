#!/bin/bash
# Installs and launches the APK in the emulator, then dumps the logs.
APK="$1"
PKG="org.supertuxkart.stk_dbg"
adb wait-for-device
adb shell 'while [ -z "$(getprop sys.boot_completed)" ]; do sleep 2; done'
adb logcat -c
echo "=== install"
adb install -r "$APK" 2>&1 | tail -3
echo "=== package info"
adb shell dumpsys package "$PKG" | grep -E "versionName|targetSdk|minSdk|primaryCpuAbi|nativeLibraryDir|legacyNativeLibraryDir|flags=" | head -8
echo "=== launch (am start -W)"
adb shell am start -W -n "$PKG/$PKG.SuperTuxKartActivity" 2>&1 | tail -15
for i in 1 2 3 4; do
  sleep 15
  echo "t+$((i*15))s pid: $(adb shell pidof $PKG)"
done
adb logcat -d > logcat-full.txt 2>&1
adb exec-out screencap -p > screen.png 2>/dev/null
echo "=== crash buffer"
adb logcat -d -b crash 2>&1 | tail -60
echo "=== lines mentioning the app"
grep -E "stk_dbg|supertuxkart|SuperTuxKart|SDL|libmain|AndroidRuntime|FATAL EXCEPTION|SIGSEGV|SIGABRT|Fatal signal|UnsatisfiedLink|dlopen failed|cannot locate symbol|tombstone" logcat-full.txt \
  | grep -vE "PackageManager|com\.android\.stk|Instant App|DefaultPermGrant|CarrierSvc|ImsResolver|MediaPlayerList" | head -120 | cut -c1-300
echo "=== tombstone/backtrace area"
grep -n -E "DEBUG +: (backtrace|#[0-9]+ pc|signal|Abort message|pid:)" logcat-full.txt | head -40 | cut -c1-300
exit 0
