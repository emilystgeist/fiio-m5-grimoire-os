#!/usr/bin/env bash
set -e

adb shell "mkdir -p /data/m5_apps/ui /mnt/sd_0/apps"

for bin in libm5launcher.so m5_launcher m5_calc m5_moon m5_kaoss m5_scry m5_scrobble m5_lockmoon; do
    adb push "build/$bin" "/tmp/$bin"
    adb shell "mv /tmp/$bin /data/m5_apps/$bin && chmod +x /data/m5_apps/$bin"
done

adb push apps/*.sh /mnt/sd_0/apps/

adb push custom_ui/ui /tmp/m5_ui_sync
adb shell "cp -rf /tmp/m5_ui_sync/* /data/m5_apps/ui/ && rm -rf /tmp/m5_ui_sync"
[ -f custom_ui/ui/home/btn_home_record.png ] && adb shell "cp /data/m5_apps/ui/home/btn_home_record.png /data/m5_apps/btn_home_record.png"

[ -d custom_ui/boot ] && adb push custom_ui/boot /tmp/m5_boot && adb shell "rm -rf /data/m5_apps/boot && mv /tmp/m5_boot /data/m5_apps/boot"
[ -d custom_ui/shutdown ] && adb push custom_ui/shutdown /tmp/m5_shutdown && adb shell "rm -rf /data/m5_apps/shutdown && mv /tmp/m5_shutdown /data/m5_apps/shutdown"

adb shell "[ ! -f /usr/project/bin/play.sh.stock ] && cp /usr/project/bin/play.sh /usr/project/bin/play.sh.stock || true"
adb push scripts/play.sh /tmp/play.sh
adb shell "mv /tmp/play.sh /usr/project/bin/play.sh && chmod +x /usr/project/bin/play.sh"

echo "Deployed complete FiiO M5 Grimoire OS! Reboot to activate."
