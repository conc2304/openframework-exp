# Deploy templates

Source-controlled templates for the systemd service and X11 session script
that run this app on a target Linux device. These were extracted from
`rockpi-runbook.md`, which documents the live Rock Pi 4B / Armbian
installation — the templates here are the same content, parameterized with
`__PLACEHOLDER__` tokens instead of the real Rock Pi values.

**Status: Rock Pi 4B / Armbian-verified. Not yet tested on Raspberry Pi OS.**
See [`../docs/raspberry-pi-migration-notes.md`](../docs/raspberry-pi-migration-notes.md)
before reusing these on a Raspberry Pi — display output naming, GPU driver,
and X session behavior can all differ from Armbian.

## Files

- `systemd/fireplace-waterfall.service.template` — launches the app via
  `startx` on a dedicated VT so the main console/SSH session stays usable.
- `x11/xinitrc.template` — the X session script the service runs: starts
  `openbox`, disables screen blanking/DPMS, forces an HDMI mode, then execs
  the app binary.

## Installing on a target device

1. Copy each template to its real location and fill in the placeholders
   (each file lists what to replace at the top):

   ```bash
   sudo cp deploy/systemd/fireplace-waterfall.service.template \
       /etc/systemd/system/fireplace-waterfall.service
   # edit /etc/systemd/system/fireplace-waterfall.service

   cp deploy/x11/xinitrc.template ~/.xinitrc
   chmod +x ~/.xinitrc
   # edit ~/.xinitrc
   ```

2. Reload systemd and enable the service:

   ```bash
   sudo systemctl daemon-reload
   sudo systemctl enable --now fireplace-waterfall.service
   ```

3. Verify before trusting autostart — run the app manually first (see
   "Validate manual launch before systemd autostart" in
   `docs/raspberry-pi-migration-notes.md`).

## Why these aren't applied automatically

Both files describe a specific machine (user, display output, VT number,
binary path). This repo intentionally does not install them onto any real
device — that stays a manual, reviewed step per target.
