# Pocket AIS Joystick RGB LED Protocol & Frontend API

## Hardware Protocol (`/dev/ttyS1`)

- **Power gate**: `/sys/kernel/debug/regulator/vcc-led/enable` (`0` = off, `1` = on)
- **Serial port**: `/dev/ttyS1`, **`9600 8N1`**, write-only, single-byte commands (~1.04 ms/byte)
- **Command bytes**:
  - `0x20..0x23` (32..35): LED count init (`4 / 8 / 12 / 16`; Pocket AIS uses `12` -> `0x22`)
  - `0x01..0x09` (1..9): `1=Green`, `2=Blue`, `3=Red`, `4=Cyan`, `5=Yellow`, `6=Magenta`, `7=White`, `8=Rainbow scroll`, `9=Off`
  - `0x11..0x18` (17..24): Breathing modes (`17..23` single-color breath, `24` rainbow breath)
  - `0x2F..0x32` (47..50): 4 hardware brightness levels (`byte = 51 - level`, where `level = 1..4`)

## Frontend Socket API (`/run/baseos-led.sock`)

`baseos-ledd --daemon` runs automatically at boot and listens on Unix datagram socket `/run/baseos-led.sock` (`SOCK_DGRAM`, `0666`). Any frontend can send non-blocking UTF-8 text commands at 20–60 Hz with ~1–2 ms hardware latency:

| Command | Example | Behavior |
| --- | --- | --- |
| `audio <lvl>` | `audio 82` | Smooth envelope follower + automatic beat-triggered color cycling (`lvl` 0..100); auto-restores saved mode after 3s silence |
| `audio <lvl> <bass> <mid> <treb>` | `audio 85 90 40 20` | 3-band music reactive (bass -> Red/Magenta, mid -> Green/Yellow, treble -> Blue/Cyan, peak -> White) |
| `rgb <r> <g> <b>` | `rgb 255 80 0` | Quantizes 0..255 RGB to 7-color palette + 4 hardware brightness levels (0 = off) |
| `beat <lvl> [color]` | `beat 4 red` | Direct 1-byte beat pulse |
| `mode <name>` | `mode cyan` / `mode rainbow` | Static or built-in MCU effect |
| `bri <1-4>` | `bri 3` | Hardware brightness level (`0` = off) |
| `demo` | `demo` | Built-in 4-second simulated music pulse demo |
| `restore` | `restore` | Restore persisted `/data/led.conf` state |
| `off` / `stop` | `off` | Turn off LEDs and cut `vcc-led` power |

### C / SDL2 Example (3 lines in audio callback)

```c
int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = "/run/baseos-led.sock" };
sendto(fd, msg, strlen(msg), MSG_DONTWAIT, (struct sockaddr *)&a, sizeof(a));
```

### Python Example

```python
import socket
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
s.sendto(b"audio 85 90 35 20", "/run/baseos-led.sock")
```

### CLI Shortcut

```sh
baseos-led demo
baseos-led bri 4
baseos-led mode cyan
baseos-led rgb 0 255 180
baseos-led audio 85 90 35 20
```
