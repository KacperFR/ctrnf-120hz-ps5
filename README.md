# CTR Nitro-Fueled 120Hz / 120FPS Payload & Homebrew App (PS5 14.xx)

A toggleable **PS5 14.xx ELF payload + Homebrew Launcher app** for **Crash Team Racing Nitro-Fueled** (`CUSA13795` US / `CUSA14876` EU, Update `01.21`) that:

1. **Negotiates 120Hz display output** via `libSceVideoOut` (with automatic 60Hz fallback).
2. **Unlocks 120 FPS** by removing CTR NF's double-buffered VSync / flip-rate lock (`0x017a9d90`, base patch credit: `illusion`).
   - *Why all existing patches say "60 FPS":* Removing the flip-rate divisor (`flipRate = 0`) makes the game present on **every VBlank** — which is **60 FPS** at 60Hz, and **up to 120 FPS** when the PS5 outputs 120Hz.
3. **Acts like a toggleable Homebrew App** — launch once to enable, launch again to disable (live original-byte restore, zero game restart required!), or open the built-in dark-mode Web Control Panel at `http://<PS5-IP>:6120`.

---

## Features

- **PS5 14.xx Ready (Firmware-Independent):** Built with `ps5-payload-dev/sdk` (`prospero-clang`). Uses `sysctl` (`KERN_PROC_PROC` / `KERN_PROC_VMMAP`), `sceKernelGetAppInfo`, `mdbg_copyin`/`mdbg_copyout` with automatic `ptrace(PT_IO)` fallback, and dynamic `libSceVideoOut.sprx` resolution — no brittle hardcoded 4.xx kernel offsets.
- **Safe Live Enable / Disable:** Captures and backs up CTR NF's original bytes before patching, validates against empty/padding pages, and restores exact original bytes when disabled or unloaded.
- **Extra 120Hz Toggles:**
  - **120 FPS Unlocked** (`FlipRate 0`) / **60 FPS Locked** (`FlipRate 1 @ 120Hz`) / **30 FPS Stock**
  - **Disable Motion Blur** (`0x00ef0f52` — strongly recommended at 120Hz)
  - **1080p Performance Mode** (`0x017a9db3` — extra GPU headroom to hold 120 FPS)
  - **PS5 Toast Notifications** (`sceKernelSendNotificationRequest`)
- **Persistent Config:** Saved automatically to `/data/ctrnf120/config.ini`. Logs written to `/data/ctrnf120/ctrnf120.log`.

---

## Installation & Usage on PS5 (14.xx)

### Prerequisites on PS5
1. Enable **120 Hz Output → Automatic** in PS5 **Settings → Screen and Video → Video Output** (requires a 120Hz-capable TV/monitor & HDMI 2.0/2.1).
2. Have **Crash Team Racing Nitro-Fueled** updated to **`01.21`** (`CUSA13795` or `CUSA14876`).
3. Run your PS5 14.xx jailbreak chain + ELF Loader (`elfldr` on port `9021`) and/or `websrv` (Homebrew Launcher).

### Option 1: Install as a Toggleable Homebrew App (`websrv` / Homebrew Launcher)
1. Download **`CTRNF-120Hz-PS5-Homebrew.zip`** from the **GitHub Actions** run artifacts (or Releases).
2. Copy the `homebrew/CTRNF-120Hz/` folder to your PS5 at:
   ```text
   /data/homebrew/CTRNF-120Hz/
   ├── eboot.elf
   ├── homebrew.js
   └── sce_sys/
       └── icon0.png
   ```
3. Open **PS5 Homebrew Launcher (`websrv`)** and select **CTR NF 120Hz / 120FPS**:
   - **Click once** → Starts the background daemon and **ENABLES** 120Hz + 120FPS (PS5 toast pops up).
   - **Click again** → **DISABLES** the patch live and restores stock bytes.
   - Or choose **Open Full Control Panel (:6120)** for live toggles, display status, and logs!

### Option 2: Send Standalone Payload (`ctrnf120.elf`) from PC
```bash
# Send to PS5 elfldr (port 9021)
python scripts/ctrnf120_cli.py send <PS5_IP> ctrnf120.elf

# Toggle ON / OFF remotely
python scripts/ctrnf120_cli.py toggle <PS5_IP>

# Check live status & logs
python scripts/ctrnf120_cli.py status <PS5_IP>

# Or open the built-in Homebrew UI in any browser:
# http://<PS5_IP>:6120
```

### Companion XML Patch (`ps-patch-system` / `GoldHEN`)
`patches/CTRNF-120FPS-Orbis.xml` is also included if you use `ps-patch-system` alongside the daemon (includes `NeoRequires="120hz"` metadata).

---

## Notes on PS4 Backwards Compatibility & 120Hz

- When a PS4 game is in the foreground, `SceShellCore` owns the main `libSceVideoOut` handle; if `sceVideoOutConfigureOutputModeEx` reports that the foreground app owns VideoOut, the daemon logs the exact return code (`0x...`) in the Web UI and `/data/ctrnf120/ctrnf120.log`. Pairing `ctrnf120.elf` with PS5 **120 Hz Output: Automatic** (and a 120Hz-enabled container / `ps-patch-system` if required by your 14.xx setup) ensures the display negotiates 120Hz while the eboot patch unlocks the game to 120 FPS.
- If your regional dump uses a different `01.21` offset, you can set `fps_vaddr_override=0x...` and `custom_title_id=CUSAxxxxx` in `/data/ctrnf120/config.ini`.

---

## Building from Source

### GitHub Actions (Automatic)
Every push to `main` builds `ctrnf120.elf` and `CTRNF-120Hz-PS5-Homebrew.zip` using `ps5-payload-dev/sdk` + `clang-18` / `lld-18` via `.github/workflows/build.yml`.

### Local (Linux / WSL2 with `ps5-payload-dev/sdk`)
```bash
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
make homebrew
```

### Docker
```bash
docker build -t ctrnf120-builder .
```

## Credits
- **illusion0001 / illusion** — Original CTR Nitro-Fueled `01.21` VSync/FPS & Motion Blur patch research
- **TroyWarez** — 1080p resolution patch
- **ps5-payload-dev / John Törnblom** — `ps5-payload-sdk`, `elfldr`, and `websrv`
