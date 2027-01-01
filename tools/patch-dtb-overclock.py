#!/usr/bin/env python3
"""Surgically append RK3562 2.16 GHz & 2.208 GHz CPU OPP entries to a verified DTB.

Uses `dtc` to decompile the hardware-verified `rk3562-ais.dtb`, appends
`opp-2160000000` and `opp-2208000000` (both native PLL rates in `clk-rk3562.c`,
within RK817 DCDC_REG2 `vdd_cpu` 1.35 V ceiling) right after `opp-2016000000`,
and recompiles back to DTB without altering any other board node or phandle.

Boot safety: `baseos-init` caps `policy0/scaling_max_freq` to 2016000 kHz on cold
boot so the 2.208 GHz OPP is only engaged when FluxUI enters Overclock mode.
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

        if "opp-2208000000" in text:
            shutil.copy2(src, dst)
            print(f"patch-dtb-overclock: {src.name} already contains opp-2208000000")
            return 0

        pat = re.compile(r"(opp-2016000000\s*\{[^}]*\};)", re.MULTILINE)
        match = pat.search(text)
        if not match:
            print(
                f"patch-dtb-overclock: opp-2016000000 node not found in {src}",
                file=sys.stderr,
            )
            return 1

        patched = text[: match.end()] + OC_OPP_BLOCK + text[match.end() :]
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

        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(dtb_tmp, dst)
        print(
            f"patch-dtb-overclock: patched {dst} (+opp-2160000000, +opp-2208000000, "
            f"{dst.stat().st_size} bytes)"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
