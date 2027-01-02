# Shared by BaseOS boot scripts. Append across boots, without forcing a sync.
# Never touch the frontend card while the USB host owns it.
select_early_boot_log() {
	LOG=/data/fluxos-boot.log
	( : >> "$LOG" ) 2>/dev/null || LOG=/tmp/fluxos-boot.log
}

select_boot_log() {
	LOG=/tmp/fluxos-boot.log
	if [ ! -s /run/usb-storage-device ] \
		&& { [ -e /run/sdcard-mounted ] || mountpoint -q /mnt/sdcard 2>/dev/null; } \
		&& ( : >> /mnt/sdcard/fluxos-boot.log ) 2>/dev/null; then
		LOG=/mnt/sdcard/fluxos-boot.log
	fi
}

log() {
	{ read -r log_uptime log_idle < /proc/uptime
		printf '%s %s\n' "$log_uptime" "$*" >> "$LOG"; } 2>/dev/null || :
}

# Pre-card update checks and expansion run synchronously in rcS. Preserve their
# diagnostics until rcS (or a later session mount retry) can append to the card.
flush_early_boot_log() {
	[ "$LOG" = /mnt/sdcard/fluxos-boot.log ] || return 0
	if [ -f /data/fluxos-boot.log ]; then
		{ cat /data/fluxos-boot.log >> "$LOG" \
			&& rm -f /data/fluxos-boot.log; } 2>/dev/null || :
	fi
}
