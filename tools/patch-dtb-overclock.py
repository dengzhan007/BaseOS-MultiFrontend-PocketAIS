#!/usr/bin/env python3
"""Surgically patch the verified RK3562 `rk3562-ais.dtb`:
  1. Append `opp-2160000000` and `opp-2208000000` CPU OPP entries right after
     `opp-2016000000` (capped to 2016000 kHz on cold boot by `baseos-init`).
  2. Enable the on-chip Synopsys DesignWare hardware watchdog (`watchdog@ffa60000`,
     `compatible = "snps,dw-wdt"`) by changing `status = "disabled";` to
     `status = "okay";` so `power-quiesce.sh` can arm `/dev/watchdog0` before
     `reboot -f` as a hardware reset failsafe.
"""

import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

OC_OPP_BLOCK = """
		opp-2160000000 {
			opp-supported-hw = <0xf9 0xffff>;
			opp-hz = /bits/ 64 <2160000000>;
			opp-microvolt = <1200000 1200000 1250000>;
			opp-microvolt-L0 = <1200000 1200000 1250000>;
			opp-microvolt-L1 = <1187500 1187500 1250000>;
			opp-microvolt-L2 = <1175000 1175000 1250000>;
			opp-microvolt-L3 = <1150000 1150000 1250000>;
			opp-microvolt-L4 = <1125000 1125000 1250000>;
			clock-latency-ns = <40000>;
		};

		opp-2208000000 {
			opp-supported-hw = <0xf9 0xffff>;
			opp-hz = /bits/ 64 <2208000000>;
			opp-microvolt = <1250000 1250000 1275000>;
			opp-microvolt-L0 = <1250000 1250000 1275000>;
			opp-microvolt-L1 = <1237500 1237500 1275000>;
			opp-microvolt-L2 = <1225000 1225000 1275000>;
			opp-microvolt-L3 = <1200000 1200000 1275000>;
			opp-microvolt-L4 = <1175000 1175000 1275000>;
			clock-latency-ns = <40000>;
		};
"""


def enable_dw_wdt(text: str) -> tuple[str, bool]:
    """Enable watchdog@ffa60000 (snps,dw-wdt) with a 5s (~5.59s HW TOP @ 24MHz) timeout."""
    pat = re.compile(r"(watchdog@ffa60000\s*\{[^}]*\};)", re.MULTILINE)
    match = pat.search(text)
    if not match:
        return text, False
    block = match.group(1)
    new_block = block
    if 'status = "okay";' not in new_block:
        new_block = new_block.replace('status = "disabled";', 'status = "okay";', 1)
        if new_block == block:
            return text, False
    if "timeout-sec" not in new_block:
        new_block = new_block.replace(
            'status = "okay";',
            'timeout-sec = <5>;\n\t\tstatus = "okay";',
            1,
        )
    return text[: match.start()] + new_block + text[match.end() :], True


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <input.dtb> <output.dtb>", file=sys.stderr)
        return 2

    src = Path(sys.argv[1])
    dst = Path(sys.argv[2])
    if not src.is_file():
        print(f"patch-dtb-overclock: missing input DTB: {src}", file=sys.stderr)
        return 1

    dtc = shutil.which("dtc")
    if not dtc:
        print("patch-dtb-overclock: dtc not found in PATH", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="rk3562-oc-dtb-") as td:
        dts_in = Path(td) / "in.dts"
        dts_out = Path(td) / "out.dts"
        dtb_tmp = Path(td) / "out.dtb"

        subprocess.run(
            [dtc, "-q", "-I", "dtb", "-O", "dts", "-o", str(dts_in), str(src)],
            check=True,
        )
        text = dts_in.read_text(encoding="utf-8")

        patched = text
        if "opp-2208000000" not in patched:
            pat = re.compile(r"(opp-2016000000\s*\{[^}]*\};)", re.MULTILINE)
            match = pat.search(patched)
            if not match:
                print(
                    f"patch-dtb-overclock: opp-2016000000 node not found in {src}",
                    file=sys.stderr,
                )
                return 1
            patched = patched[: match.end()] + OC_OPP_BLOCK + patched[match.end() :]

        patched, wdt_ok = enable_dw_wdt(patched)
        if not wdt_ok:
            print(
                f"patch-dtb-overclock: watchdog@ffa60000 node not found or not enabled in {src}",
                file=sys.stderr,
            )
            return 1

        dts_out.write_text(patched, encoding="utf-8")

        subprocess.run(
            [dtc, "-q", "-I", "dts", "-O", "dtb", "-o", str(dtb_tmp), str(dts_out)],
            check=True,
        )

        # Round-trip verification
        verify = subprocess.run(
            [dtc, "-q", "-I", "dtb", "-O", "dts", str(dtb_tmp)],
            check=True,
            capture_output=True,
            text=True,
        ).stdout
        for node in ("opp-2016000000", "opp-2160000000", "opp-2208000000"):
            if node not in verify:
                print(f"patch-dtb-overclock: verification failed, missing {node}", file=sys.stderr)
                return 1
        wdt_verify = re.search(r"watchdog@ffa60000\s*\{[^}]*\};", verify, re.MULTILINE)
        if (
            not wdt_verify
            or 'status = "okay";' not in wdt_verify.group(0)
            or "timeout-sec" not in wdt_verify.group(0)
        ):
            print("patch-dtb-overclock: verification failed, watchdog@ffa60000 not okay/timeout-sec missing", file=sys.stderr)
            return 1

        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(dtb_tmp, dst)
        print(
            f"patch-dtb-overclock: patched {dst} (+opp-2160000000, +opp-2208000000, "
            f"+dw-wdt@ffa60000, {dst.stat().st_size} bytes)"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
