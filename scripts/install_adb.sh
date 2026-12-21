#!/usr/bin/env bash
set -e

adb shell "mkdir -p /data/m5_apps/ui/home /data/m5_apps/ui/lock_screen /data/m5_apps/ui/playing /mnt/sd_0/apps"

for bin in libm5launcher.so m5_launcher m5_calc m5_moon m5_kaoss m5_scry; do
    adb push "build/$bin" "/tmp/$bin"
    adb shell "mv /tmp/$bin /data/m5_apps/$bin && chmod +x /data/m5_apps/$bin"
done

adb push apps/*.sh /mnt/sd_0/apps/

adb push custom_ui/home/*.png /tmp/
adb shell "mv /tmp/btn_home_*.png /data/m5_apps/ui/home/ 2>/dev/null || true"
[ -f custom_ui/home/btn_home_record.png ] && adb push custom_ui/home/btn_home_record.png /tmp/btn_home_record.png && adb shell "mv /tmp/btn_home_record.png /data/m5_apps/btn_home_record.png"

adb push custom_ui/lock_screen/*.png /tmp/
adb shell "mv /tmp/*.png /data/m5_apps/ui/lock_screen/ 2>/dev/null || true"

adb push custom_ui/playing/*.png /tmp/
adb shell "mv /tmp/*.png /data/m5_apps/ui/playing/ 2>/dev/null || true"

[ -d custom_ui/boot ] && adb push custom_ui/boot /tmp/m5_boot && adb shell "rm -rf /data/m5_apps/boot && mv /tmp/m5_boot /data/m5_apps/boot"
[ -d custom_ui/shutdown ] && adb push custom_ui/shutdown /tmp/m5_shutdown && adb shell "rm -rf /data/m5_apps/shutdown && mv /tmp/m5_shutdown /data/m5_apps/shutdown"

adb shell "[ ! -f /usr/project/bin/play.sh.stock ] && cp /usr/project/bin/play.sh /usr/project/bin/play.sh.stock || true"
adb push scripts/play.sh /tmp/play.sh
adb shell "mv /tmp/play.sh /usr/project/bin/play.sh && chmod +x /usr/project/bin/play.sh"

echo "Deployed! Reboot the M5 to activate."
