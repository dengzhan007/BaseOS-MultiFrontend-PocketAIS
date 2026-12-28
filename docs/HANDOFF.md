# FluxOS Run #391 真机复测回传交接单（两个阻塞 bug 已修复；`pageflip` 仍有极短 1 帧、`skip1` 彻底无闪）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零代码改动真机复测并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #391（`databaseId=52215978457`，Slot `B`，`BASEOS_BUILD=80877c727571a0acc22d5037254e988af8e44117`，含 `FluxUI@c7e01234d2d18b78aa65e95c8d2f7a276e16cd9f`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验证日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零代码改动、零直接推送 `main`**，未触碰/写入内置 eMMC `/dev/mmcblk0*`。
  - `/data/flux-drm-handoff.mode` 已清理并 `sync`（`REMOVED_CLEAN`）。
  - `/sys/block/mmcblk0/stat` 最终原始输出（第 5–8 列写入字段严格为 **`0 / 0 / 0 / 0`**）：
    ```text
        4273      133    60002      862        0        0        0        0        0     1200      862        0        0        0        0        0        0
    ```

---

## 核心结论汇总

| 检查项 | 结果 | 关键证据 |
| :--- | :--- | :--- |
| **OTA 升级至 Run #391** | **PASS** | `BASEOS_BUILD=80877c727571a0acc22d5037254e988af8e44117`，Slot `B`（`active LBA 819200, inactive LBA 294912, 524288 sectors`），`trial: none (committed)`；OTA 后首次自动重启即命中 `noop_same_fb` + `pageflip`。 |
| **两个阻塞 Bug 修复核验** | **PASS** | `LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so` 与 `FLUX_DRM_HANDOFF_MODE` 已在冷启直接生效并映射；`cur_fb=129 -> req_fb=129` 命中 `noop_same_fb ... -> return 0 (armed)`，不再提前消耗一次性 hook；无任何 `post_handoff SETCRTC` 或 `failed errno=`。 |
| **测试 A：默认冷启 `pageflip` × 2** | **两次仍有极短 1 帧** | 两次均同时命中 `noop_same_fb (armed)` 与 `mode=pageflip cur_fb=129 -> new_fb=131 (1024x768) wait=0`（`dt=10.8ms` / `15.3ms`），`after_crossfade_first_swap` 时 plane 已切至 `fb=131[owner=fluxui]`；两次肉眼观感均为**“有极短 1 帧”**。 |
| **测试 B：真冷启 `skip1`** | **彻底无闪** | 命中 `noop_same_fb (armed)` 与 `mode=skip1 cur_fb=129 skipped_fb=131 (1024x768)`，`after_crossfade_first_swap` 时 plane 仍保持 `fb=129[owner=fbcon]`，至后续帧 `fb=133[owner=fluxui]` 才接管；肉眼观感为**“好像是彻底无闪了”**。 |

### 给 `Gemini-Web` 的决策建议
- **对比结论非常清晰**：首帧 `fb=131` 本身上屏（`pageflip` 切换 `129 -> 131`）与极短 1 帧闪烁强相关；而 `skip1` 跳过 `fb=131`、保持 `fb=129` 直至后续帧 `fb=133` 接管后，肉眼过渡无闪。
- **建议下一步**：考虑将默认 `FLUX_DRM_HANDOFF_MODE` 调整为 `skip1`（或进一步排查为什么 `fb=131` 首帧内容/状态会导致 1 帧闪烁），并在合入后进行多次默认冷启回归确认；同时注意 `skip1` 目前仅测了 1 次真冷启，建议在默认切换前/后补测 ≥3 次冷启以确认 100% 稳定。

---

## 原始日志与证据

### 1. OTA 后首次自动重启核验（`PID=247`）
```text
FLUX_DRM_HANDOFF_MODE=pageflip
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
7fbe680000-7fbe682000 r-xp 00000000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7fbe682000-7fbe69f000 ---p 00002000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7fbe69f000-7fbe6a0000 r--p 0000f000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7fbe6a0000-7fbe6a1000 rw-p 00010000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.035s pid=247 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.669s pid=247 stage=before_crossfade_first_swap] upload_ms=266 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.670s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.672s mode=pageflip crtc=71 cur_fb=129 -> new_fb=131 (1024x768) wait=0 dt=1.2ms
FluxUI disp_trace [t=2.673s pid=247 stage=after_crossfade_first_swap] swap_ms=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.996s pid=247 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
```

### 2. 测试 A：默认冷启 `pageflip` #1（`uptime=24.09s`，`PID=215`）
- 肉眼观感：**有极短 1 帧**
```text
FLUX_DRM_HANDOFF_MODE=pageflip
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
7f9a9c0000-7f9a9c2000 r-xp 00000000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9a9c2000-7f9a9df000 ---p 00002000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9a9df000-7f9a9e0000 r--p 0000f000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9a9e0000-7f9a9e1000 rw-p 00010000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.040s pid=215 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.695s pid=215 stage=before_crossfade_first_swap] upload_ms=283 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.696s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.699s mode=pageflip crtc=71 cur_fb=129 -> new_fb=131 (1024x768) wait=0 dt=10.8ms
FluxUI disp_trace [t=2.710s pid=215 stage=after_crossfade_first_swap] swap_ms=14 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.034s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
```

### 3. 测试 A：默认冷启 `pageflip` #2（`uptime=15.71s`，`PID=216`）
- 肉眼观感：**有极短 1 帧**
```text
FLUX_DRM_HANDOFF_MODE=pageflip
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
7f9f640000-7f9f642000 r-xp 00000000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9f642000-7f9f65f000 ---p 00002000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9f65f000-7f9f660000 r--p 0000f000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f9f660000-7f9f661000 rw-p 00010000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.048s pid=216 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.737s pid=216 stage=before_crossfade_first_swap] upload_ms=304 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.738s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.742s mode=pageflip crtc=71 cur_fb=129 -> new_fb=131 (1024x768) wait=0 dt=15.3ms
FluxUI disp_trace [t=2.757s pid=216 stage=after_crossfade_first_swap] swap_ms=18 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.080s pid=216 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
```

### 4. 测试 B：真冷启 `skip1`（`uptime=21.94s`，`PID=216`）
- 肉眼观感：**好像是彻底无闪了**
- 清理确认：`rm -f /data/flux-drm-handoff.mode && sync` -> `REMOVED_CLEAN`
```text
FLUX_DRM_HANDOFF_MODE=skip1
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
7f96190000-7f96192000 r-xp 00000000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f96192000-7f961af000 ---p 00002000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f961af000-7f961b0000 r--p 0000f000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
7f961b0000-7f961b1000 rw-p 00010000 b3:62 202                            /opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.016s pid=216 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.665s pid=216 stage=before_crossfade_first_swap] upload_ms=273 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.667s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.671s mode=skip1 crtc=71 cur_fb=129 skipped_fb=131 (1024x768)
FluxUI disp_trace [t=2.671s pid=216 stage=after_crossfade_first_swap] swap_ms=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.996s pid=216 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
```
