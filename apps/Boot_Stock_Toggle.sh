#!/bin/sh
if [ -f /mnt/sd_0/boot_stock ]; then
    rm -f /mnt/sd_0/boot_stock
else
    touch /mnt/sd_0/boot_stock
fi
