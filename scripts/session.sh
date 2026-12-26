#!/bin/sh
# Session actions, run by src/session.cpp. Uses loginctl where there is one, and
# otherwise falls back to shutdown, the kernel suspend interface and closing
# the window manager.
set -eu

as_root() {
    if [ "$(id -u)" -eq 0 ]; then
        "$@"
    elif ! sudo -n "$@"; then
        echo "Needs passwordless sudo for: $*" >&2
        exit 1
    fi
}

# On FreeBSD the operator group may do this without root.
as_operator() {
    if id -Gn | grep -qw operator; then
        "$@"
    else
        as_root "$@"
    fi
}

action=${1:-}
case "$action" in
    suspend|reboot|poweroff|logout) ;;
    *) echo "Usage: $0 {suspend|reboot|poweroff|logout}" >&2; exit 2 ;;
esac

if command -v loginctl >/dev/null 2>&1; then
    if [ "$action" = logout ]; then
        exec loginctl terminate-session "${XDG_SESSION_ID:-self}"
    fi
    exec loginctl "$action"
fi

if [ "$(uname -s)" = FreeBSD ]; then
    case "$action" in
        suspend) as_operator /usr/sbin/acpiconf -s 3; exit ;;
        reboot) as_operator /sbin/shutdown -r now; exit ;;
        # -h would halt without turning the power off.
        poweroff) as_operator /sbin/shutdown -p now; exit ;;
    esac
fi

case "$action" in
    suspend) as_root sh -c 'echo mem > /sys/power/state' ;;
    reboot) as_root /sbin/shutdown -r now ;;
    poweroff) as_root /sbin/shutdown -h now ;;
    logout)
        # The session ends with its window manager.
        for wm in wmd77 pwm whiplash wasp openbox; do
            if pkill -TERM -u "$(id -u)" -x "$wm"; then
                exit 0
            fi
        done
        echo "No supported window manager is running" >&2
        exit 1
        ;;
esac
