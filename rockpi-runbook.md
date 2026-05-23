# Fireplace Waterfall Rock Pi Runbook

A small reference for future maintenance of the Rock Pi 4B installation running the openFrameworks `FireplaceWaterfall` app.

---

## Quick Commands

### Service control

Stop the app:

```bash
sudo systemctl stop fireplace-waterfall.service
```

Start the app:

```bash
sudo systemctl start fireplace-waterfall.service
```

Restart the app:

```bash
sudo systemctl restart fireplace-waterfall.service
```

Check whether the app service is running:

```bash
sudo systemctl status fireplace-waterfall.service --no-pager -l
```

Enable app launch on boot:

```bash
sudo systemctl enable fireplace-waterfall.service
```

Disable app launch on boot:

```bash
sudo systemctl disable fireplace-waterfall.service
```

Check whether boot launch is enabled:

```bash
sudo systemctl is-enabled fireplace-waterfall.service
```

Reload systemd after editing the service file:

```bash
sudo systemctl daemon-reload
```

---

## Logs

Follow live service logs:

```bash
journalctl -u fireplace-waterfall.service -f
```

Show logs from the current boot:

```bash
journalctl -u fireplace-waterfall.service -b --no-pager -n 200
```

Show detailed failure logs:

```bash
journalctl -xeu fireplace-waterfall.service --no-pager -n 120
```

Check previous boot logs:

```bash
journalctl -u fireplace-waterfall.service -b -1 --no-pager -n 200
```

Check warning/error logs from the previous boot:

```bash
journalctl -b -1 --no-pager -p warning -n 200
```

---

## SSH / Network

SSH by hostname:

```bash
ssh conc@rockpi-4b
```

SSH by current IP we observed:

```bash
ssh conc@192.168.0.26
```

Ping the Pi:

```bash
ping rockpi-4b
```

Verbose SSH debug:

```bash
ssh -vvv -o ConnectTimeout=10 conc@192.168.0.26
```

Bypass shell startup if normal SSH login hangs:

```bash
ssh -t conc@192.168.0.26 'bash --noprofile --norc'
```

---

## Display / X11 Debugging

Find the running Xorg process and its auth file:

```bash
ps -ef | grep '[X]org'
```

Example output includes:

```text
-auth /tmp/serverauth.ABC123
```

Use that auth file with `xrandr`:

```bash
XAUTHORITY=/tmp/serverauth.ABC123 DISPLAY=:0 xrandr
```

Verbose display info:

```bash
XAUTHORITY=/tmp/serverauth.ABC123 DISPLAY=:0 xrandr --verbose
```

Force HDMI output to 1080p:

```bash
XAUTHORITY=/tmp/serverauth.ABC123 DISPLAY=:0 xrandr --output HDMI-1 --mode 1920x1080 --rate 60
```

Inspect X windows and app window size:

```bash
DISPLAY=:0 XAUTHORITY=/tmp/serverauth.ABC123 xwininfo -root -tree
```

Check HDMI / DRM / EDID kernel messages:

```bash
dmesg | grep -iE "hdmi|drm|edid|mode|connector" | tail -n 120
```

---

## Audio / Projector Keepalive Debugging

List audio devices:

```bash
aplay -l
```

Observed HDMI audio device:

```text
card 1: hdmisound [hdmi-sound]
```

Test HDMI audio output:

```bash
speaker-test -D hw:1,0 -c 2 -r 48000 -t sine -f 20
```

Stop the test:

```text
Ctrl + C
```

---

## Power Notes

Do **not** rely on the projector USB port to power the Rock Pi unless the projector explicitly supports enough current.

Recommended installation wiring:

```text
Rock Pi power adapter -> Rock Pi
Rock Pi HDMI -> Projector
```

A projector USB port may power down, current-limit, or brown out the Rock Pi, which can make HDMI disappear and cause the projector to sleep.

---

## Important Files / Inventory

| File | Purpose | Notes |
|---|---|---|
| `/etc/systemd/system/fireplace-waterfall.service` | systemd service that launches the app on boot | Uses `startx` on `vt7` so SSH/tty1 stays usable. Run `sudo systemctl daemon-reload` after edits. |
| `/home/conc/.xinitrc` | X session startup script | Starts `openbox`, disables screen blanking, forces HDMI mode, then launches the app. |
| `/home/conc/launch.sh` | Old/manual launch helper | Originally ran `sudo startx /home/conc/.xinitrc -- :0`. The current service should start X directly instead. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/src/main.cpp` | openFrameworks app entrypoint | Should explicitly set the window size to 1920x1080 before fullscreen to avoid projector EDID choosing 800x600. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/bin/FireplaceWaterfall` | Built app binary | This is what `.xinitrc` executes. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/bin/data/calibration.json` | Projection calibration corners | Currently identity/fullscreen corners. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/bin/data/images/fireplace_mask.png` | Active mask image | Loaded by `ImageMapProcessor` at startup. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/bin/data/web` | Web control UI static files | Served by the app at port `8080`. |
| `/boot/armbianEnv.txt` | Armbian boot arguments | Can be used to force HDMI mode at kernel boot, e.g. `video=HDMI-A-1:1920x1080@60D`. Edit carefully. |
| `/home/conc/.local/share/xorg/Xorg.0.log` | Xorg log file | Useful for display and X startup failures. |
| `/etc/X11/Xwrapper.config` | Xorg permission wrapper config | We used this to allow systemd/user-launched X. |
| `/home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/Makefile` | Build entrypoint | Run `make Release -j4` from the project directory after source changes. |

---

## Current Recommended `fireplace-waterfall.service`

```ini
[Unit]
Description=Fireplace Waterfall openFrameworks App
After=systemd-user-sessions.service network-online.target
Wants=network-online.target
Conflicts=display-manager.service

[Service]
Type=simple
User=conc
Group=conc
WorkingDirectory=/home/conc
Environment=HOME=/home/conc
Environment=USER=conc
Environment=DISPLAY=:0

ExecStartPre=/bin/sleep 10

TTYPath=/dev/tty7
StandardInput=tty-force
StandardOutput=journal
StandardError=journal

ExecStart=/usr/bin/startx /home/conc/.xinitrc -- :0 vt7 -keeptty -nolisten tcp

Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
```

---

## Current Recommended `.xinitrc`

```bash
#!/bin/bash

openbox &

xset s off
xset -dpms
xset s noblank

xrandr --output HDMI-1 --mode 1920x1080 --rate 60 || true

(
  sleep 5
  DISPLAY=:0 xrandr --output HDMI-1 --mode 1920x1080 --rate 60 || true
) &

cd /home/conc/openFrameworks/apps/myApps/FireplaceWaterfall/bin
exec ./FireplaceWaterfall
```

---

## Recommended `main.cpp` Window Setup

```cpp
#include "ofApp.h"
#include "ofMain.h"
#include "Core/AppVersion.h"

int main() {
  ofLogNotice("Boot") << "OF App     v" << APP_VERSION;
  ofLogNotice("Boot") << "Frontend   v" << FRONTEND_VERSION;

  ofGLFWWindowSettings settings;
  settings.setSize(1920, 1080);
  settings.windowMode = OF_FULLSCREEN;

  auto window = ofCreateWindow(settings);

  ofRunApp(window, std::make_shared<ofApp>());
  ofRunMainLoop();
}
```

---

## Build / Restart Flow After Source Changes

```bash
cd /home/conc/openFrameworks/apps/myApps/FireplaceWaterfall
make Release -j4
sudo systemctl restart fireplace-waterfall.service
```

---

## Troubleshooting Checklist

### App does not start on boot

```bash
sudo systemctl status fireplace-waterfall.service --no-pager -l
journalctl -u fireplace-waterfall.service -b --no-pager -n 200
```

### SSH login hangs

Try:

```bash
ssh -t conc@192.168.0.26 'bash --noprofile --norc'
```

Then disable app boot temporarily:

```bash
sudo systemctl disable fireplace-waterfall.service
sudo systemctl stop fireplace-waterfall.service
sudo reboot
```

### Projector starts at 800x600

Check:

```bash
ps -ef | grep '[X]org'
XAUTHORITY=/tmp/serverauth.ABC123 DISPLAY=:0 xrandr
```

Look for:

```text
1920x1080 ... *current
```

If app causes mode switch, confirm `src/main.cpp` uses:

```cpp
settings.setSize(1920, 1080);
settings.windowMode = OF_FULLSCREEN;
```

### Projector goes to sleep

Check:

```bash
XAUTHORITY=/tmp/serverauth.ABC123 DISPLAY=:0 xrandr --verbose
aplay -l
```

Test HDMI audio:

```bash
speaker-test -D hw:1,0 -c 2 -r 48000 -t sine -f 20
```

Also verify the Rock Pi is powered from a proper wall adapter, not the projector USB port.