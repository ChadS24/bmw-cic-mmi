#!/bin/ksh
# CarPlay (CPPlugin) installer for the BMW CIC HIGH (encoded as /fs/usb0/copie_scr.sh).
#
#  1. Copies dspload from the stick to /tmp: the helper for byte compares, the DSP image and the reboot.
#  2. CPL/install.sh: logs to the stick, CarPlay's files, its settings.
#  3. Reboots the CIC only if something changed (so it never loops).
# Its report goes to the stick only: CPLINSTALL.TXT.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 022
USB=/fs/usb0
PAY="$USB/CPL"
LOG="$USB/CPLINSTALL.TXT"
PLUG=/mnt/EFS_RO/Hmi/data/ro/Plugins
V=/tmp/cpl_dspload
[ -d "$PAY" ] || exit 0
VER=
[ -f "$USB/VERSION" ] && read VER <"$USB/VERSION"
echo "CarPlay installer ${VER:-(no VERSION on the stick)}" >"$LOG" || exit 80
exec >>"$LOG" 2>&1
flush() {
    /bin/sync 2>/dev/null
    sync 2>/dev/null
}

cp "$PAY/dspload" "$V" && chmod 755 "$V" || {
    echo NO_HELPER
    flush
    exit 81
}
"$V" verify "$V" "$PAY/dspload" || {
    echo HELPER_BAD
    flush
    exit 81
}
CHANGED=0
# inst SRC DST MODE: copy only if different, verify, atomic rename
inst() {
    if "$V" verify "$2" "$1"; then
        echo "SAME $2"
        return 0
    fi
    cp "$1" "$2.new" || {
        echo "CP_FAIL $2"
        return 1
    }
    "$V" verify "$2.new" "$1" || {
        echo "VERIFY_FAIL $2"
        rm -f "$2.new"
        return 1
    }
    chmod "$3" "$2.new"
    mv -f "$2.new" "$2" || {
        echo "MV_FAIL $2"
        return 1
    }
    "$V" verify "$2" "$1" || {
        echo "FINAL_FAIL $2"
        return 1
    }
    echo "INSTALLED $2"
    CHANGED=1
}

. "$PAY/install.sh"

flush
if [ "$CHANGED" = 1 ]; then
    echo "INSTALLED_REBOOTING"
    flush
    "$V" sysreboot
else
    echo "UP_TO_DATE_NO_REBOOT"
fi
flush
exit 0
