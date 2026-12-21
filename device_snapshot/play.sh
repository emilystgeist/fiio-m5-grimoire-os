#!/usr/bin/env bash
source /etc/profile

if [ ! -f /mnt/sd_0/boot_stock ]; then
    [ -d /data/m5_apps/boot ] && mount --bind /data/m5_apps/boot /usr/project/res/theme/boot
    [ -d /data/m5_apps/shutdown ] && mount --bind /data/m5_apps/shutdown /usr/project/res/theme/shutdown
    [ -f /data/m5_apps/btn_home_record.png ] && mount --bind /data/m5_apps/btn_home_record.png /usr/project/res/theme/theme1/home/btn_home_record.png
    [ -f /data/m5_apps/home_en ] && mount --bind /data/m5_apps/home_en /usr/project/res/language/en/home

    for f in /data/m5_apps/ui/home/*.png; do
        b=$(basename "$f")
        [ -f "/usr/project/res/theme/theme1/home/$b" ] && mount --bind "$f" "/usr/project/res/theme/theme1/home/$b"
    done

    for f in /data/m5_apps/ui/lock_screen/*.png; do
        b=$(basename "$f")
        [ -f "/usr/project/res/theme/theme1/lock_screen/$b" ] && mount --bind "$f" "/usr/project/res/theme/theme1/lock_screen/$b"
    done

    for f in /data/m5_apps/ui/playing/*.png; do
        b=$(basename "$f")
        [ -f "/usr/project/res/theme/theme1/playing/$b" ] && mount --bind "$f" "/usr/project/res/theme/theme1/playing/$b"
    done

    [ -f /data/m5_apps/libm5launcher.so ] && export LD_PRELOAD=/data/m5_apps/libm5launcher.so
fi

/usr/project/bin/player_daemon
