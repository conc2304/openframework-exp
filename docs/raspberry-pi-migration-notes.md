# Raspberry Pi migration notes

The current production deployment is a **Rock Pi 4B running Armbian**, not a
Raspberry Pi. This doc is an honest gap list, not a guide — none of it has
been run against real Raspberry Pi hardware. Treat every item below as
"needs verification on a Pi," not "known to work."

## Portable in spirit, needs re-verification

These patterns should carry over conceptually but the exact values are
Rock Pi-specific and must be re-measured on a Pi:

- **systemd service launching X via `startx` on a dedicated VT**
  (`deploy/systemd/fireplace-waterfall.service.template`) — the overall
  shape (avoid a display manager, start X directly from systemd, keep a
  console/SSH session free) is a reasonable approach on Raspberry Pi OS
  too. The VT number, TTY device, and username placeholders need real
  Pi values.
- **`.xinitrc` starting `openbox` + disabling DPMS + forcing an HDMI mode**
  (`deploy/x11/xinitrc.template`) — same shape, different output names
  (see below).
- **`rsync`-based deploy + remote `make -j4`** (`scripts/deploy.sh`) — the
  mechanism (no git on target, just a file mirror + remote build) is
  portable. Only `REMOTE_HOST`/`REMOTE_USER`/`REMOTE_PATH` change.
- **Window forced to 1920x1080 fullscreen in `src/main.cpp`** before
  `OF_FULLSCREEN` to avoid the projector's EDID picking a low-res mode —
  this defensive pattern is display-stack-agnostic and should stay.

## Rock Pi / Armbian-specific — will likely need rework

- **`/boot/armbianEnv.txt`** kernel boot args for forcing HDMI mode. Raspberry
  Pi OS has no Armbian boot config; the equivalent is `/boot/firmware/config.txt`
  (`hdmi_mode`, `hdmi_group`, or `video=` kernel cmdline args depending on
  Pi OS version and whether KMS/FKMS is active). Do not assume the syntax
  transfers.
- **`/etc/X11/Xwrapper.config` tweak to allow systemd/user-launched X** — Pi
  OS's default Xwrapper policy may differ; re-verify whether this step is
  even necessary there.
- **HDMI output naming** (`HDMI-1` in the current `xrandr` commands) — Raspberry
  Pi's display driver (especially the VC4/KMS driver on Pi 4/5) commonly
  exposes outputs as `HDMI-A-1` / `HDMI-A-2` for dual-HDMI boards, not
  `HDMI-1`. Run `xrandr` on the actual Pi to get real output names before
  writing them into `xinitrc.template`'s `__HDMI_OUTPUT__`.
- **Audio device naming** (`card 1: hdmisound` in `aplay -l`) — Pi's onboard
  audio/HDMI audio device numbering is different hardware and will report
  different card/device indices. Re-run `aplay -l` on the Pi.
- **Power wiring note** ("don't power the Rock Pi from the projector's USB
  port") is Rock Pi hardware-specific advice but the underlying caution —
  verify the Pi's power adapter can sustain the load when also driving
  attached peripherals — still applies and should be re-checked for the
  Pi's specific power budget (Pi 4/5 are notably more current-hungry than
  a Rock Pi 4B under load).

## Package list — not yet confirmed for Raspberry Pi OS

The Rock Pi runbook never enumerates an explicit apt package list (it
documents commands assuming `openbox`, `xrandr`, `aplay`, `speaker-test`,
and an X server are already present). Before a Pi migration, build the
actual list by working backward from the binaries the runbook commands
depend on, e.g.:

```bash
sudo apt install --no-install-recommends \
  xserver-xorg openbox x11-xserver-utils alsa-utils
```

Confirm package names against the target Raspberry Pi OS release (Bookworm
vs. Bullseye have shuffled some X11/Wayland defaults) — do not copy this
list in blind.

## Likely display stack differences

- Raspberry Pi OS (Bookworm and later) defaults to a Wayland compositor
  (`labwc`/`wayfire`) on the desktop image, not raw Xorg+openbox. The
  current approach (`startx` + `openbox` + `xrandr`) assumes an X11
  session. Decide explicitly whether to:
  - use Raspberry Pi OS **Lite** (no desktop, X11-only, closer to the
    current Rock Pi setup), or
  - port the kiosk approach to Wayland (different tooling: `wlr-randr`
    instead of `xrandr`, different DPMS/screen-blanking mechanism).
- openFrameworks' GLFW backend on Linux targets X11/EGL; verify it runs
  under whichever stack is chosen before committing to it.

## Validate manual launch before systemd autostart

Do this on the Pi before installing/enabling the systemd service, so a
boot-time X/HDMI failure doesn't lock you out of a working console:

```bash
# 1. Build first
cd ~/openFrameworks/apps/myApps/FireplaceWaterfall
make Release -j4

# 2. Launch the X session manually from a console/SSH session, foreground,
#    so you see errors directly instead of only in journalctl
startx ~/.xinitrc -- :1 vt2 -keeptty -nolisten tcp
# (use a different VT/display than the one you're SSH'd in on, e.g. :1/vt2,
# so a crash doesn't take down your only session)

# 3. Confirm the app actually drew fullscreen at the right resolution
DISPLAY=:1 xrandr   # or wlr-randr under Wayland

# 4. Only once that works manually, install the systemd service + xinitrc
#    from deploy/, then:
sudo systemctl daemon-reload
sudo systemctl enable --now fireplace-waterfall.service
```

If the manual launch fails, fix it there first — debugging a failed
`startx` from journalctl alone (no live tty access) is much slower.
