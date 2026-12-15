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
adb shell am start -W -n "$PKG/$PKG.SuperTuxKartActivity" 2>&1 | grep -E "Status|Error|Exception" 
for i in 1 2 3 4 5 6 7 8; do
  sleep 15
  echo "t+$((i*15))s running? $(adb shell ps -A | grep -c tuxkart.stk_dbg)  focus: $(adb shell dumpsys window | grep -m1 mCurrentFocus | cut -c1-120)"
done
adb logcat -d > logcat-full.txt 2>&1
adb exec-out screencap -p > screen.png 2>/dev/null
echo "=== visible UI text"
adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1
adb shell cat /sdcard/ui.xml 2>/dev/null | grep -o 'text="[^"]*"' | grep -v 'text=""' | head -20
echo "=== process events"
adb logcat -d -b events 2>&1 | grep -E "am_proc_died|am_crash|am_anr|am_kill|am_proc_start" | grep stk_dbg | cut -c1-250 | tail -10
echo "=== crash buffer"
adb logcat -d -b crash 2>&1 | tail -60
echo "=== app log, last 70 lines (excluding extraction noise)"
PID=$(grep -m1 -oE "Start proc [0-9]+:$PKG" logcat-full.txt | grep -oE "[0-9]+")
echo "app pid was: $PID"
grep -E " $PID +[0-9]+ " logcat-full.txt | grep -vE "Extracting|Creating directory|Check data files|Path doesn't have" | tail -70 | cut -c1-300
echo "=== native crash (tombstone) lines"
grep -E "DEBUG +:|Fatal signal|SIGSEGV|SIGABRT|signal [0-9]+ " logcat-full.txt | head -40 | cut -c1-300
exit 0
