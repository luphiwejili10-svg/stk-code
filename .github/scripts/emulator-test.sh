#!/bin/bash
# Installs and launches the APK in the emulator, then dumps the logs.
APK="$1"
PKG="org.supertuxkart.stk_dbg"
adb wait-for-device
adb shell 'while [ -z "$(getprop sys.boot_completed)" ]; do sleep 2; done'
adb logcat -c
echo "=== install"
adb install -r "$APK" 2>&1 | tail -3
echo "=== launch"
adb shell monkey -p "$PKG" -c android.intent.category.LAUNCHER 1 2>&1 | tail -2
for i in 1 2 3 4 5 6; do
  sleep 15
  echo "t+$((i*15))s pid: $(adb shell pidof $PKG)"
done
echo "=== crash buffer"
adb logcat -d -b crash 2>&1 | tail -60
echo "=== filtered full log"
adb logcat -d 2>&1 | grep -E "AndroidRuntime|DEBUG|libc |SDL|stk|STK|SuperTux|FATAL|F/|signal|Abort|dlopen|UnsatisfiedLink|cannot locate|not found" | head -150
adb exec-out screencap -p > screen.png 2>/dev/null
adb logcat -d > logcat-full.txt 2>&1
exit 0
