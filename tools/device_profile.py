#!/usr/bin/env python3
"""Read and validate BaseOS RK3562 (Pocket AIS) device profiles."""

from __future__ import annotations

import argparse
import json
import shlex
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_PROFILES = ROOT / "devices.json"
REQUIRED_FIELDS = {
    "id",
    "model",
    "baseos_device",
    "model_string",
    "soc",
    "dtb",
    "tf_device",
    "emmc_device",
    "bootlogo_width",
    "bootlogo_height",
    "panel_rotation_ccw",
    "wifi",
    "fan",
    "hdmi",
}
PANEL_ROTATIONS = (0, 90, 180, 270)


def die(message: str) -> "None":
    raise SystemExit(f"device-profile: {message}")


def load_profiles(path: Path = DEFAULT_PROFILES) -> list[dict]:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        die(f"cannot read {path}: {error}")
    if data.get("schema") != 1 or not isinstance(data.get("targets"), list):
        die(f"unsupported profile schema in {path}")
    targets = data["targets"]
    ids: set[str] = set()
    for profile in targets:
        missing = REQUIRED_FIELDS - profile.keys()
        if missing:
            die(f"profile is missing {', '.join(sorted(missing))}")
        target = profile["id"]
        if not target or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789-" for c in target):
            die(f"invalid target id: {target!r}")
        if target in ids:
            die(f"duplicate target id: {target}")
        if profile["tf_device"] == profile["emmc_device"]:
            die(f"{target}: tf_device and emmc_device must not be identical")
        if profile["panel_rotation_ccw"] not in PANEL_ROTATIONS:
            die(f"{target}: invalid panel_rotation_ccw")
        ids.add(target)
    return targets


def get_profile(target: str, path: Path = DEFAULT_PROFILES) -> dict:
    for profile in load_profiles(path):
        if profile["id"] == target:
            return profile
    known = " ".join(p["id"] for p in load_profiles(path))
    die(f"unknown target {target!r}; expected one of: {known}")


def shell_profile(profile: dict) -> None:
    mapping = {
        "PROFILE_TARGET": profile["id"],
        "PROFILE_MODEL": profile["model"],
        "PROFILE_BASEOS_DEVICE": profile["baseos_device"],
        "PROFILE_MODEL_STRING": profile["model_string"],
        "PROFILE_SOC": profile["soc"],
        "PROFILE_DTB": profile["dtb"],
        "PROFILE_TF_DEVICE": profile["tf_device"],
        "PROFILE_EMMC_DEVICE": profile["emmc_device"],
        "PROFILE_BOOTLOGO_WIDTH": profile["bootlogo_width"],
        "PROFILE_BOOTLOGO_HEIGHT": profile["bootlogo_height"],
        "PROFILE_PANEL_ROTATION_CCW": profile["panel_rotation_ccw"],
        "PROFILE_WIFI": int(profile["wifi"]),
        "PROFILE_FAN": int(profile["fan"]),
        "PROFILE_HDMI": int(profile["hdmi"]),
        "PROFILE_BACK_KEY_GPIO": profile.get("back_key_gpio", "GPIO2_A0"),
    }
    for key, value in mapping.items():
        print(f"{key}={shlex.quote(str(value))}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--profiles", type=Path, default=DEFAULT_PROFILES)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list")
    sp = sub.add_parser("shell")
    sp.add_argument("target")
    args = parser.parse_args()
    if args.command == "list":
        print(" ".join(p["id"] for p in load_profiles(args.profiles)))
    elif args.command == "shell":
        shell_profile(get_profile(args.target, args.profiles))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
