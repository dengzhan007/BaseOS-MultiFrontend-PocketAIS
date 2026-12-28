# FluxOS Run #387 真机验证回传交接单（`libflux_drm_handoff.so` 冷启未加载 + `cur_fb=129 -> new_fb=129` 提前消耗一次性 hook）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零代码改动真机验证并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #387（Slot `A`，`BASEOS_BUILD=69726cb23ab7fa75832c65a00349239cbf0c9985`，含 `FluxUI@07cbe1aa`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验证日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零代码/系统文件改动、零直接推送 `main`**，未触碰/写入内置 eMMC `/dev/mmcblk0*`。
  - `/sys/block/mmcblk0/stat` 最终原始输出（写入字段第 5–8 列全部严格为 **`0 / 0 / 0 / 0`**）：
    ```text
        4564      606    83204     1018        0        0        0        0        0     1537     1018        0        0        0        0        0        0
    ```
  - 验证 B 期间仅在内存中 `kill -STOP 208` 暂停 `frontend-session` 防其弹诊断页，未修改 rootfs 任何文件。

---

## 核心结论汇总

| 检查项 | 结果 | 关键证据 |
| :--- | :--- | :--- |
| **OTA 升级至 Run #387** | **PASS** | `BASEOS_BUILD=69726cb23ab7fa75832c65a00349239cbf0c9985`，slot `A`（active LBA `294912`），`trial: none (committed)`；`/opt/fluxui/lib/libflux_drm_handoff.so` 大小 **`70696` bytes**；`mmcblk0` 写入全为 `0`。*(注：`baseos-reboot` 软重启曾落回原厂 eMMC，手动长按电源关机再开机后成功进入 TF 卡 slot A。)* |
| **测试 A：默认冷启（`pageflip`）** | **FAIL（根本未加载 `.so`）** | 用户观感“有闪烁”；`/proc/241/cmdline` 为直接启动 `/opt/fluxui/bin/fluxui`，`/proc/241/environ` 无 `LD_PRELOAD` 与 `FLUX_DRM_HANDOFF_MODE`，`/proc/241/maps` 为 `NOT_MAPPED`，`/tmp/fluxui.log` 无任何 `[drm-handoff]` 日志。 |
| **测试 B：零编译 `launch.sh` A/B 对比（`pageflip` / `skip1` / `off`）** | **三者均仍有极短 1 帧闪烁（hook 被 `129 -> 129` 提前消耗）** | 通过 `launch.sh` 成功映射 `libflux_drm_handoff.so` 后，**无论 `pageflip` 还是 `skip1`，命中的都是 `cur_fb=129 -> new_fb=129` / `skipped_fb=129`**，导致 `g_handoff_done = 1` 被提前消耗，紧接着真正切到 `fb=131[owner=fluxui]` 的 `SETCRTC` 直接直通放行。 |
| **回归快检（`pageflip` + `LD_PRELOAD` 激活）** | **启动正常，退出闪黑+闪一下游戏画面** | 内置直连 libretro（`gba / mgba_libretro.so`，`N 逆转裁判3[简] CGP小组.gba`）连续进退 2 次：启动/预热/自动读档与 SRAM 读写均正常；退出时先黑屏再闪一下游戏画面才回到 FluxUI。 |

---

## 两个 100% 实锤的阻塞 Bug（需上游双仓分别修复）

### Bug 1（`FluxOS`）：`/usr/sbin/frontend-session` 绕过 `/opt/fluxui/launch.sh`
- `/opt/fluxui/launch.sh` 末尾已正确配置：
  ```sh
  export FLUX_DRM_HANDOFF_MODE="${FLUX_DRM_HANDOFF_MODE:-pageflip}"
  if [ "$FLUX_DRM_HANDOFF_MODE" != "off" ] && [ -r "$PKG_DIR/lib/libflux_drm_handoff.so" ]; then
    ...
    export LD_PRELOAD="$PKG_DIR/lib/libflux_drm_handoff.so"
  fi
  ```
- 但 `/usr/sbin/frontend-session` 为省 subshell，直接运行：
  ```sh
  "$FLUXUI_BIN" --platforms /opt/fluxui/config/platforms.toml --games "$FLUXUI_GAMES_DIR" >/tmp/fluxui.log 2>&1
  ```
  且 `frontend-session` 自身没有注入 `FLUX_DRM_HANDOFF_MODE` / `LD_PRELOAD`，导致冷启完全未加载 `libflux_drm_handoff.so`。
- **修复建议**：在 `FluxOS` 的 `frontend-session` 直接启动 `"$FLUXUI_BIN"` 前同步导出 `FLUX_DRM_HANDOFF_MODE="${FLUX_DRM_HANDOFF_MODE:-pageflip}"` 与 `LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so`（与 `launch.sh` 保持一致）。

### Bug 2（`FluxUI`）：`tools/drm-handoff/flux_drm_handoff.c` 在 `cur_fb=129 -> req_fb=129` 时提前置 `g_handoff_done = 1`
- 真机实测（`pageflip` 与 `skip1` 均稳定复现）：在 `before_crossfade_first_swap`（`fb=129[owner=fbcon]`）与 `after_crossfade_first_swap`（`fb=131[owner=fluxui]`）之间，SDL2 KMSDRM 会**先发出一次同缓冲 `DRM_IOCTL_MODE_SETCRTC(crtc=71, cur_fb=129 -> req_fb=129)`**，然后才发出真正切换到 `fb=131` 的 `SETCRTC`。
- 当前 `FluxUI@07cbe1aa` 的 `tools/drm-handoff/flux_drm_handoff.c` 在第一次命中后无条件置了 `g_handoff_done = 1`，把一次性拦截机会浪费在 `129 -> 129` 上，放行了真正引发闪烁的 `129 -> 131`。
- **修复建议**：在 `flux_drm_handoff.c` 判断 `modes_match(&cur.mode, &req->mode)` 后，增加 `cur.fb_id != req->fb_id` 条件（或当 `cur.fb_id == req->fb_id` 时不置 `g_handoff_done = 1`，直通/忽略该次同缓冲 `SETCRTC`），保留一次性拦截给真正切换 `fb_id`（`129 -> 131`）的那一次调用。
- **可选诊断增强**：同时打印后续（或被忽略的）`SETCRTC` 的 `cur_fb -> req_fb` 与 `ret`，方便下一轮一眼确认 `129 -> 131` 是否被 `pageflip` / `skip1` 真正拦截。

---

## 原始日志与证据附录

### 1. 升级确认
```text
PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (AISLPC Pocket AIS)"
BASEOS_VERSION=0.1.0-rk3562-alpha
BASEOS_BUILD=69726cb23ab7fa75832c65a00349239cbf0c9985
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
-rwxr-xr-x    1 1001     1001         70696 Jan  1  1970 /opt/fluxui/lib/libflux_drm_handoff.so
```

### 2. 测试 A：冷启默认路径（PID `241`，未加载 `.so`）
- `/proc/241/cmdline`：`/opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --games /mnt/sdcard/Roms`
- `/proc/241/environ`（过滤 `LD_|FLUX|DRM|SDL`）：无 `LD_PRELOAD`、无 `FLUX_DRM_HANDOFF_MODE`
- `/proc/241/maps`（过滤 `handoff`）：`NOT_MAPPED`
- 关键日志：
```text
FluxUI disp_trace [t=4.722s pid=241 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.758s pid=241 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=7.081s pid=241 stage=handoff_skipped] default=keep_fbcon_until_crossfade | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=8.059s pid=241 stage=before_crossfade_first_swap] upload_ms=535 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=8.077s pid=241 stage=after_crossfade_first_swap] swap_ms=17 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=8.400s pid=241 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=4710ms uptime_ui=8400ms total=3693ms (pre_ui=14ms fb0=35ms sdl=2327ms canvas=259ms state=104ms assets=0ms audio=0ms sys_web=1ms first_render=53ms crossfade=895ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=2326ms (dlopen=739ms sdl_init=1446ms win_ctx=115ms gles_dlopen=0ms ui_shader=11ms(hit) ui_tex=3ms evdev=3ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=53ms (theme=cover-gallery mode=decl bg=30ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=3ms text=1ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 3. 测试 B：`launch.sh` A/B 对比（满屏 100% 亮灰 `#c0c0c0` `fb0` 停留 `2.5s` 后启动）
- **`pageflip` #1（PID `4035`）— 观感：仍有极短 1 帧闪烁**
  ```text
  FluxUI disp_trace [t=262.360s pid=4035 stage=after_fb0_capture] fb0=Some(non_black=100.0% luma=192 ctr=#c0c0c0 tl=#c0c0c0) | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  FluxUI disp_trace [t=262.550s pid=4035 stage=before_crossfade_first_swap] upload_ms=18 alpha=0.0 | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  [drm-handoff] t=262.551s mode=pageflip crtc=71 cur_fb=129 -> new_fb=129 (1024x768) wait=0 dt=9.0ms
  FluxUI disp_trace [t=262.577s pid=4035 stage=after_crossfade_first_swap] swap_ms=25 | planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]]
  ```
- **`pageflip` #2（PID `4619`）— 观感：好像还是仍有极短 1 帧闪烁**
  ```text
  FluxUI disp_trace [t=300.722s pid=4619 stage=after_fb0_capture] fb0=Some(non_black=100.0% luma=192 ctr=#c0c0c0 tl=#c0c0c0) | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  FluxUI disp_trace [t=300.903s pid=4619 stage=before_crossfade_first_swap] upload_ms=18 alpha=0.0 | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  [drm-handoff] t=300.904s mode=pageflip crtc=71 cur_fb=129 -> new_fb=129 (1024x768) wait=0 dt=0.9ms
  FluxUI disp_trace [t=300.922s pid=4619 stage=after_crossfade_first_swap] swap_ms=17 | planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]]
  ```
- **`skip1`（PID `5071`）— 观感：仍有极短 1 帧闪烁**
  ```text
  FluxUI disp_trace [t=328.201s pid=5071 stage=after_fb0_capture] fb0=Some(non_black=100.0% luma=192 ctr=#c0c0c0 tl=#c0c0c0) | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  FluxUI disp_trace [t=328.391s pid=5071 stage=before_crossfade_first_swap] upload_ms=19 alpha=0.0 | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  [drm-handoff] t=328.392s mode=skip1 crtc=71 cur_fb=129 skipped_fb=129 (1024x768)
  FluxUI disp_trace [t=328.407s pid=5071 stage=after_crossfade_first_swap] swap_ms=15 | planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]]
  ```
- **`off` 基线（PID `5559`）— 观感：仍有极短 1 帧闪烁**
  ```text
  FluxUI disp_trace [t=358.307s pid=5559 stage=after_fb0_capture] fb0=Some(non_black=100.0% luma=192 ctr=#c0c0c0 tl=#c0c0c0) | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  FluxUI disp_trace [t=358.500s pid=5559 stage=before_crossfade_first_swap] upload_ms=19 alpha=0.0 | planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]]
  FluxUI disp_trace [t=358.532s pid=5559 stage=after_crossfade_first_swap] swap_ms=31 | planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]]
  ```

### 4. 回归快检（`pageflip` + `LD_PRELOAD`，PID `6600`）
- `/proc/6600/maps` 已确认加载 `/opt/fluxui/lib/libflux_drm_handoff.so`；`/proc/6600/environ` 已确认 `FLUX_DRM_HANDOFF_MODE=pageflip`、`LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so`。
- `[drm-handoff] t=435.641s mode=pageflip crtc=71 cur_fb=129 -> new_fb=129 (1024x768) wait=0 dt=16.1ms`
- 启动游戏：`gba / mgba_libretro.so`（`N 逆转裁判3[简] CGP小组.gba`），连续进退 2 次，`prewarm_ms=18ms` / `11ms`，`auto-loaded resume.state` / `auto-saved resume.state` 与 SRAM 读写均正常。
- 退出观感：用户反馈“启动正常，退出的时候会黑屏再闪一下游戏画面以后才退出”。
- 遗留态说明：测试结束时 `frontend-session`（PID `208`）保持内存态 `STOP`（未改磁盘），下次重启即恢复默认状态。

---

## 待上游 `Gemini-Web` 拍板与下一步

1. 在 `FluxOS` 修复 `/usr/sbin/frontend-session`，直接启动 `fluxui` 前同步注入 `FLUX_DRM_HANDOFF_MODE` 与 `LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so`。
2. 在 `FluxUI` 修复 `tools/drm-handoff/flux_drm_handoff.c`，跳过/忽略 `cur.fb_id == req->fb_id`（不提前置 `g_handoff_done = 1`），确保真正拦截到 `cur_fb=129 -> new_fb=131`。
3. 合并双仓修复并产出新 `FluxOS` Run 后，再交回 `Antigravity` 复测冷启 `pageflip` / `skip1`（及可选跟进 GBA 游戏退出时“黑屏再闪一下游戏画面”的单独排查）。
