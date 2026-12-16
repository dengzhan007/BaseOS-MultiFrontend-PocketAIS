#!/bin/sh
# Built-in BaseOS Self-Test frontend launcher.
# Runs the full 7-subsystem check (Runtime, Mali-G52 GPU, ALSA audio, Wi-Fi,
# Storage/A-B/eMMC, Battery/Thermal/Inputs, SSH/ADB/mDNS) and displays results
# on screen before returning to Control Center.
exec /usr/sbin/baseos-selftest --display
