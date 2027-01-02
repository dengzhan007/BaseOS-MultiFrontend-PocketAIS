# Shared quiesce sequence for fluxos-reboot and fluxos-poweroff on Pocket AIS (RK3562).
#
# Going through BusyBox init's ::shutdown:/etc/init.d/rcK teardown can hang on
# USB-attached boots or leave dirty FAT state. Instead, both reboot and poweroff
# stop Pocket AIS hardware services (eMMC bridge, fan, LED), stop processes
# holding persistent mounts, unbind USB gadgets cleanly, flush and remount
# persistent filesystems read-only, and then execute direct kernel restart or
# RK817 PMIC poweroff.

POWER_FORCE=0
POWER_DELAY=0

power_parse_args() {
	while [ "$#" -gt 0 ]; do
		case "$1" in
			-f|-fn|-nf) POWER_FORCE=1 ;;
			-n) ;; # BusyBox sync-skip flag; we still sync unless forced
			-d)
				shift
				[ "$#" -gt 0 ] || { echo "usage: ${0##*/} [-f] [-n] [-d seconds]" >&2; exit 2; }
				case "$1" in ''|*[!0-9]*) echo "${0##*/}: invalid delay: $1" >&2; exit 2 ;; esac
				POWER_DELAY="$1"
				;;
			-d*)
				dval="${1#-d}"
				case "$dval" in ''|*[!0-9]*) echo "${0##*/}: invalid delay: $dval" >&2; exit 2 ;; esac
				POWER_DELAY="$dval"
				;;
			-h|--help)
				echo "usage: ${0##*/} [-f] [-n] [-d seconds]" >&2
				exit 0
				;;
			*)
				echo "${0##*/}: unknown option: $1" >&2
				exit 2
				;;
		esac
		shift
	done
}

power_mount_rw() {
	awk -v target="$1" '
		$2 == target {
			n = split($4, opts, ",")
			for (i = 1; i <= n; i++) if (opts[i] == "rw") { found = 1; exit }
		}
		END { exit found ? 0 : 1 }
	' "${BASEOS_PROC_MOUNTS:-/proc/mounts}" 2>/dev/null
}

power_holders() {
	[ -z "${BASEOS_POWER_TEST_MODE:-}" ] || return 0
	for p in /proc/[0-9]*; do
		pid="${p#/proc/}"
		[ "$pid" -gt 1 ] && [ "$pid" -ne "$$" ] || continue
		match=0
		for link in "$p/root" "$p/cwd" "$p/exe" "$p"/fd/*; do
			[ -L "$link" ] || continue
			target="$(readlink "$link" 2>/dev/null || :)"
			case "$target" in
				/mnt/sdcard|/mnt/sdcard/*|/mnt/SDCARD|/mnt/SDCARD/*|/data|/data/*|/run/emmc-sys|/run/emmc-sys/*)
					match=1
					break
					;;
			esac
		done
		[ "$match" -eq 1 ] && printf '%s\n' "$pid"
	done
}

power_stop_holders() {
	pids="$(power_holders)"
	[ -n "$pids" ] || return 0
	for pid in $pids; do kill -TERM "$pid" 2>/dev/null || :; done
	i=0
	while [ "$i" -lt 10 ]; do
		alive=0
		for pid in $pids; do
			kill -0 "$pid" 2>/dev/null && alive=1 && break
		done
		[ "$alive" -eq 0 ] && return 0
		sleep 0.1 2>/dev/null || sleep 1
		i=$((i + 1))
	done
	for pid in $pids; do kill -KILL "$pid" 2>/dev/null || :; done
	sleep 0.1 2>/dev/null || :
}

power_quiesce() {
	trap '' TERM INT HUP
	cd / 2>/dev/null || :
	# Detach our own stdio from any caller log file on /mnt/sdcard or /data
	# so we never pin the persistent mounts we are about to remount read-only.
	if [ -z "${BASEOS_POWER_TEST_MODE:-}" ]; then
		exec </dev/null >/dev/null 2>&1
	fi

	case "$POWER_DELAY" in
		''|0|*[!0-9]*) ;;
		*) sleep "$POWER_DELAY" 2>/dev/null || : ;;
	esac

	: > "${FLUXOS_SHUTDOWN_GUARD:-/run/fluxos-shutting-down}" 2>/dev/null || :
	echo 'fluxos: power_quiesce start' > /dev/kmsg 2>/dev/null || :

	# Hard 8s failsafe watchdog: guarantees reboot/poweroff can never wedge forever.
	if [ -z "${BASEOS_POWER_TEST_MODE:-}" ]; then
		(
			sleep 8 2>/dev/null || :
			echo 'fluxos: power_quiesce watchdog forcing completion' > /dev/kmsg 2>/dev/null || :
			[ -w /sys/devices/platform/power-leds/battery_threshold ] && printf '0\n' > /sys/devices/platform/power-leds/battery_threshold 2>/dev/null || :
			[ -w /sys/class/leds/green/brightness ] && printf '0\n' > /sys/class/leds/green/brightness 2>/dev/null || :
			if [ -f "${BASEOS_POWEROFF_MARKER:-/run/poweroff-requested}" ]; then
				[ -x "${BASEOS_RK817_OFF:-/usr/sbin/fluxos-rk817-poweroff-prep}" ] && \
					"${BASEOS_RK817_OFF:-/usr/sbin/fluxos-rk817-poweroff-prep}" --poweroff 2>/dev/null || :
				exec "${BASEOS_BUSYBOX:-/bin/busybox}" poweroff -f
			else
				[ -w /sys/class/leds/red/brightness ] && printf '1\n' > /sys/class/leds/red/brightness 2>/dev/null || :
				# Arm RK3562 dw_wdt hardware watchdog (no 'V' magic close => stays ticking)
				# so a wedged kernel reboot or U-Boot hang hard-resets automatically.
				[ -w /dev/watchdog0 ] && printf '1' > /dev/watchdog0 2>/dev/null || :
				exec "${BASEOS_BUSYBOX:-/bin/busybox}" reboot -f
			fi
		) </dev/null >/dev/null 2>&1 &
	fi

	if [ "$POWER_FORCE" -eq 0 ]; then
		# Pocket AIS hardware & runtime teardown. Stop mount holders (including
		# chroot /run/emmc-sys processes like smbd) BEFORE unmounting emmc-bridge
		# so readlink /proc/<pid>/root still matches /run/emmc-sys.
		[ -x /usr/sbin/fluxos-fan ] && /usr/sbin/fluxos-fan stop 2>/dev/null || :
		# Stop joystick LED in parallel with mount holders so LED turns off cleanly with screen.
		[ -x /usr/sbin/fluxos-led ] && /usr/sbin/fluxos-led stop >/dev/null 2>&1 &
		echo 'fluxos: power_quiesce stop_holders' > /dev/kmsg 2>/dev/null || :
		# Stop FluxUI cleanly first so DRM/KMS/Mali-G52 is never mid-frame on reboot -f.
		if [ -z "${BASEOS_POWER_TEST_MODE:-}" ] && pidof fluxui >/dev/null 2>&1; then
			killall -TERM fluxui 2>/dev/null || :
			ui_wait=0
			while [ "$ui_wait" -lt 8 ] && pidof fluxui >/dev/null 2>&1; do
				sleep 0.1 2>/dev/null || break
				ui_wait=$((ui_wait + 1))
			done
		fi
		power_stop_holders
		[ -x /usr/sbin/fluxos-emmc-bridge ] && /usr/sbin/fluxos-emmc-bridge unmount 2>/dev/null || :
		# Wait briefly (up to 0.6s) for baseos-ledd to complete crisp power-off
		# synchronized with the screen before forcing vcc-led off as a safety net.
		led_wait=0
		while [ "$led_wait" -lt 6 ] && { pidof fluxos-ledd >/dev/null 2>&1 || pidof baseos-ledd >/dev/null 2>&1; }; do
			sleep 0.1 2>/dev/null || break
			led_wait=$((led_wait + 1))
		done
		[ -w /sys/kernel/debug/regulator/vcc-led/enable ] && printf '0\n' > /sys/kernel/debug/regulator/vcc-led/enable 2>/dev/null || :
		if [ -z "${BASEOS_POWER_TEST_MODE:-}" ] && power_mount_rw /data; then
			/bin/dd if=/dev/urandom of=/data/random-seed bs=512 count=1 2>/dev/null || :
		fi
		echo 'fluxos: power_quiesce swapoff' > /dev/kmsg 2>/dev/null || :
		"${BASEOS_SWAPOFF:-/sbin/swapoff}" -a 2>/dev/null || :
	fi

	# Quiesce Wi-Fi daemon & link before kernel shutdown/reboot to avoid SDIO driver races.
	if pidof wpa_supplicant >/dev/null 2>&1; then
		killall wpa_supplicant 2>/dev/null || :
		wpa_wait=0
		while [ "$wpa_wait" -lt 3 ] && pidof wpa_supplicant >/dev/null 2>&1; do
			sleep 0.1 2>/dev/null || break
			wpa_wait=$((wpa_wait + 1))
		done
	fi
	if [ -d /sys/class/net/wlan0 ] && [ -x /sbin/ip ]; then
		/sbin/ip link set wlan0 down 2>/dev/null || :
	fi

	# Quiesce ADB FunctionFS (ewdbd) cleanly before kernel reboot -f: baseos-reboot
	# is already detached via setsid, and /run/fluxos-shutting-down stops the ADB
	# replug watcher. Killing ewdbd releases /dev/usb-ffs/adb/ep* so DWC3 cannot
	# deadlock on active FunctionFS transfers during device_shutdown(), and
	# soft_connect cleanly signals disconnect to the USB host without touching g1/UDC.
	echo 'fluxos: power_quiesce usb_unbind' > /dev/kmsg 2>/dev/null || :
	if [ -z "${BASEOS_POWER_TEST_MODE:-}" ]; then
		if pidof ewdbd >/dev/null 2>&1; then
			killall -KILL ewdbd 2>/dev/null || :
			ewdb_wait=0
			while [ "$ewdb_wait" -lt 3 ] && pidof ewdbd >/dev/null 2>&1; do
				sleep 0.1 2>/dev/null || break
				ewdb_wait=$((ewdb_wait + 1))
			done
		fi
		for _sc in /sys/class/udc/*/soft_connect; do
			[ -w "$_sc" ] && printf 'disconnect\n' > "$_sc" 2>/dev/null || :
		done
	fi
	storage_file="${BASEOS_STORAGE_DEVICE_FILE:-/run/usb-storage-device}"
	udc_unbound=0
	ums_udc=/sys/kernel/config/usb_gadget/fluxos_ums/UDC
	if [ -w "$ums_udc" ]; then
		cur_udc=""
		IFS= read -r cur_udc < "$ums_udc" 2>/dev/null || cur_udc=""
		if [ -n "$cur_udc" ]; then
			printf '\n' > "$ums_udc" 2>/dev/null || :
			udc_unbound=1
		fi
	fi
	if [ "$udc_unbound" -eq 1 ] || [ -e "$storage_file" ]; then
		sleep 0.15 2>/dev/null || sleep 1
		rm -f "$storage_file" 2>/dev/null || :
	fi

	"${BASEOS_SYNC:-/bin/sync}" 2>/dev/null || :

	if [ "$POWER_FORCE" -eq 0 ]; then
		mount_bin="${BASEOS_MOUNT:-/bin/mount}"
		umount_bin="${BASEOS_UMOUNT:-/bin/umount}"
		# Unmount any nested mounts on top of /mnt/sdcard or /data, plus any
		# non-/usr/lib loop mounts (e.g. PortMaster squashfs runtimes), in
		# reverse mount order first so persistent filesystems can remount RO.
		submounts="$(awk '
			($2 ~ /^\/mnt\/sdcard\// || $2 ~ /^\/data\// || ($1 ~ /^\/dev\/loop/ && $2 != "/usr/lib")) { list[++n] = $2 }
			END { for (i = n; i >= 1; i--) print list[i] }
		' "${BASEOS_PROC_MOUNTS:-/proc/mounts}" 2>/dev/null || :)"
		for sub in $submounts; do
			"$umount_bin" "$sub" 2>/dev/null || :
		done
		for mp in /mnt/sdcard /data /; do
			power_mount_rw "$mp" || continue
			if ! "$mount_bin" -o remount,ro "$mp" 2>/dev/null; then
				[ "$mp" = / ] || "$umount_bin" "$mp" 2>/dev/null || :
			fi
		done
		# P0-3: Clear FAT32 dirty bit on TF card boot/data partitions once RO/unmounted.
		if [ -n "${BASEOS_FAT32_CLEAN_DEVS:-}" ]; then
			_fat_devs="$BASEOS_FAT32_CLEAN_DEVS"
		elif [ -z "${BASEOS_PROC_MOUNTS:-}" ]; then
			_fat_devs="/dev/mmcblk1p1 /dev/mmcblk1p4"
		else
			_fat_devs=""
		fi
		for _fdev in $_fat_devs; do
			case "$_fdev" in
				/dev/mmcblk0|/dev/mmcblk0*) continue ;;
			esac
			[ -b "$_fdev" ] || [ -f "$_fdev" ] || continue
			if awk -v d="$_fdev" '$1 == d { split($4, o, ","); for (i in o) if (o[i] == "rw") found = 1 } END { exit(found ? 0 : 1) }' "${BASEOS_PROC_MOUNTS:-/proc/mounts}" 2>/dev/null; then
				continue
			fi
			_bk_sec="$(dd if="$_fdev" bs=1 skip=50 count=2 2>/dev/null | od -An -tu1 2>/dev/null | awk 'NF>=2 { v = $1 + $2 * 256; if (v >= 1 && v <= 32) print v }')"
			[ -n "$_bk_sec" ] || _bk_sec=6
			for _sector in 0 "$_bk_sec"; do
				_sig="$(dd if="$_fdev" bs=1 skip="$((_sector * 512 + 82))" count=5 2>/dev/null || :)"
				[ "$_sig" = "FAT32" ] || continue
				printf '\000' | dd of="$_fdev" bs=1 seek="$((_sector * 512 + 65))" count=1 conv=notrunc 2>/dev/null || :
			done
		done
		"${BASEOS_SYNC:-/bin/sync}" 2>/dev/null || :
		if [ -z "${BASEOS_POWER_TEST_MODE:-}" ]; then
			# Flush TF card (mmcblk1 only, NEVER mmcblk0) block buffers after FAT32 dirty-bit clear.
			if command -v blockdev >/dev/null 2>&1 && [ -b /dev/mmcblk1 ]; then
				blockdev --flushbufs /dev/mmcblk1 2>/dev/null || :
			fi
			sleep 0.5 2>/dev/null || :
		fi
		echo 'fluxos: power_quiesce done' > /dev/kmsg 2>/dev/null || :
	fi
	# Hardware-level reboot fault-isolation marker:
	# led-3562 ignores raw brightness writes when battery_threshold > 0 (and caps
	# threshold at 100, returning EINVAL for 101). Writing 0 unlocks manual
	# brightness control immediately (verified on Run #682 T0) so we can drive
	# RED=ON, GREEN=OFF on reboot (and GREEN=OFF on poweroff) with zero delay.
	# U-Boot pocket_ais_early_power_led_on() explicitly sets red=0 and green=1, so:
	#   - Red LED ON  + black screen => wedged in Linux device_shutdown()/sys_reboot()
	#   - Green LED ON + black screen => Linux reset succeeded; wedged in U-Boot/early kernel
	if [ -z "${BASEOS_POWER_TEST_MODE:-}" ]; then
		[ -w /sys/devices/platform/power-leds/battery_threshold ] && printf '0\n' > /sys/devices/platform/power-leds/battery_threshold 2>/dev/null || :
		[ -w /sys/class/leds/green/brightness ] && printf '0\n' > /sys/class/leds/green/brightness 2>/dev/null || :
		if [ ! -f "${BASEOS_POWEROFF_MARKER:-/run/poweroff-requested}" ]; then
			[ -w /sys/class/leds/red/brightness ] && printf '1\n' > /sys/class/leds/red/brightness 2>/dev/null || :
			# Arm RK3562 dw_wdt hardware watchdog before reboot -f (never on poweroff).
			[ -w /dev/watchdog0 ] && printf '1' > /dev/watchdog0 2>/dev/null || :
		fi
	fi
}
