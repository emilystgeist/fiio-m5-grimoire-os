#!/usr/bin/env bash
source /etc/profile

if [ ! -f /mnt/sd_0/boot_stock ]; then
    [ -x /data/m5_apps/m5_lockmoon ] && /data/m5_apps/m5_lockmoon
    [ -d /data/m5_apps/boot ] && mount --bind /data/m5_apps/boot /usr/project/res/theme/boot
    [ -d /data/m5_apps/shutdown ] && mount --bind /data/m5_apps/shutdown /usr/project/res/theme/shutdown
    [ -f /data/m5_apps/btn_home_record.png ] && mount --bind /data/m5_apps/btn_home_record.png /usr/project/res/theme/theme1/home/btn_home_record.png
    [ -f /data/m5_apps/home_en ] && mount --bind /data/m5_apps/home_en /usr/project/res/language/en/home

    for dir in /data/m5_apps/ui/*; do
        [ -d "$dir" ] || continue
        dname=$(basename "$dir")
        for f in "$dir"/*.png; do
            [ -f "$f" ] || continue
            b=$(basename "$f")
            [ -f "/usr/project/res/theme/theme1/$dname/$b" ] && mount --bind "$f" "/usr/project/res/theme/theme1/$dname/$b"
        done
    done

    [ -f /data/m5_apps/libm5launcher.so ] && export LD_PRELOAD=/data/m5_apps/libm5launcher.so
fi

/usr/project/bin/player_daemon
