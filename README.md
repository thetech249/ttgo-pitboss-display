# Pit Boss Remote Display (LilyGO TTGO T-Display 16MB)

Open-source standalone firmware for an **original LilyGO TTGO T-Display (ESP32, 16MB Flash)** to monitor and control a Wi-Fi Pit Boss pellet smoker over your local LAN—no cloud account or phone app required.

## Key Features

- **Automatic Pit Boss LAN Discovery:** No need to look up your grill's IP address in your router. On Wi-Fi connect (or whenever your router assigns the grill a new DHCP IP), a non-blocking Core 0 background scanner checks mDNS and sweeps your local `/24` subnet in ~5 seconds, fingerprints the Pit Boss Mongoose JSON-RPC endpoint (`Sys.GetInfo` + `PB.GetState`), and saves the discovered IP to NVS automatically.
- **Direct Local Pit Boss RPC:** Communicates directly with `http://<grill-ip>/rpc` using the Pit Boss timed-key cipher (`Sys.GetInfo` + `PB.GetState` + `PB.SendMCUCommand`) on a dedicated FreeRTOS background task so UI animations and buttons remain instant even while the smoker is powered off.
- **Zero External Library Dependencies:** Includes a custom self-contained 40 MHz SPI `ST7789V` `240×135` 16-bit RGB565 full-frame double-buffered renderer—no global `TFT_eSPI` header edits needed.
- **4 Tear-Free 240×135 IPS Screens:**
  1. **Live Cook:** Large geometric Grill Temp & Set Temp, automatic **Elapsed Cook Timer** (`03h 42m`), active relay indicators (`FAN`, `AUG`, `IGN`, `LGT`), and **Probe 1 & Probe 2** cards (auto-expanding to P1–P4 when P3/P4 are plugged in) with target progress bars and automatic **Brisket Stall (`STALL`)** detection.
  2. **Web IP & Active Alerts:** Large `2×` bold IP address (`http://<ip>`) to open in any phone/PC browser to configure temps and alerts, live discovered Grill IP status, and a 2×2 summary of active **Pit Set**, **Low Pit Alarm**, **Probe 1 Alert**, and **Probe 2 Alert** targets.
  3. **Stall & Trend Graph:** Auto-scaled rolling temperature chart (`30m` / `2h` / `6h`) for Pit, Probe 1, and Probe 2 with `°/hr` rate-of-change.
  4. **On-Device Quick Controls:** Adjust Probe 1/2 targets, Low Pit flameout alarm, Brightness, Grill Light, Grill Set Temp, or trigger a manual **Find Pit Boss IP** LAN scan directly with the physical buttons (protected by **hold-to-confirm**).
- **First-Boot Wi-Fi Portal, Tabbed Dark-Mode Web App & 16MB Dual-OTA:**
  - On first boot, connect to the **`PitBoss-Setup-XXXX`** Wi-Fi hotspot and open `http://192.168.4.1` (automatically opens the **Settings** tab with a pre-scanned 2.4 GHz Wi-Fi dropdown).
  - Once connected, visit `http://<device-ip>` (shown on Page 2, or `http://pitboss-display.local`) for a two-tab web dashboard:
    - **Cooking Menu:** Live pit & probe gauges, one-tap Pit Temp presets (`180°–400°`), BBQ Meat Probe target presets (`Brisket 203°`, `Ribs 195°`, `Poultry 165°`, etc.), flameout/overtemp alarms, Grill Light, **Hold-to-Prime Auger** (with 12-second firmware deadman auto-cutoff), safety-gated **Power On / Relight (`FE0101FF`)** & **Power Off**, and a live `30m / 2h / 6h` `<canvas>` trend & stall graph.
    - **Settings Menu:** Wi-Fi configuration, Pit Boss LAN auto-discovery, display brightness/orientation, LiPo sleep timer, device diagnostics, and **wireless `.bin` OTA firmware updates**.
- **LiPo Battery Ready:** Automatically detects USB power vs 1S LiPo voltage (`GPIO 34` / `GPIO 14`), displays battery percentage, and supports configurable battery screen sleep with instant button/alarm wake.

## Hardware & Pinout (Original TTGO T-Display V1.1 16MB)

| Function | ESP32 GPIO |
|---|---|
| ST7789 TFT (`MOSI` / `SCLK` / `CS` / `DC` / `RST` / `BL`) | `19` / `18` / `5` / `16` / `23` / `4` |
| Top Button / Bottom Button *(USB-C on right)* | `35` / `0` |
| Battery ADC Enable / Battery Voltage Divider | `14` / `34` |

## Button Reference *(Landscape, USB-C on Right)*

| Screen | Top Button (`GPIO 35`) | Bottom Button (`GPIO 0`) |
|---|---|---|
| **Any Flashing Alarm** | Dismiss alarm | Dismiss alarm |
| **1. Live Cook** | Tap: **Web IP & Alerts** \| Hold: Flip screen 180° | Tap: Cycle brightness (`100%` / `40%` / `11%`) |
| **2. Web IP & Alerts** | Tap: **Trend Graph** | Tap: Jump to **Controls** |
| **3. Trend Graph** | Tap: **Controls** | Tap: Cycle chart span (`30m` / `2h` / `6h`) |
| **4. Controls** | Tap: **Live Cook** (or `+` while editing) | Tap: Next item (or `-` while editing) \| Hold: Edit / Toggle |
| **Power-On Reset** | Hold **both** buttons at boot to force Wi-Fi Setup AP mode | |

## Building & Flashing

With [PlatformIO](https://platformio.org/) (or via `uv` + the included PowerShell helper):

```powershell
# Compile firmware
pio run

# Upload over USB-C (replace COM11 with your serial port)
pio run -t upload --upload-port COM11

# Or on Windows with uv installed:
.\flash.ps1 -Port COM11
```

For subsequent updates, upload `.pio/build/ttgo-t-display-16mb/firmware.bin` wirelessly from the display's web dashboard (`http://<device-ip>`).

## Setup notes

- **Grill password:** enter your Pit Boss password in the web page under Settings, or leave it blank if your grill uses none. There is no default password in the code.
- **First boot:** join the `PitBoss-Setup-XXXX` Wi-Fi network and open `http://192.168.4.1`.
- **Probe alerts:** click a probe card on the web page to set an alert. The alert only runs on this display and does not change any setting on the grill.

## Disclaimer

This is an unofficial community project and is not affiliated with or endorsed by Pit Boss or Dansons. It talks to the grill using the same local protocol as the official app, which was worked out from existing community projects. Use it at your own risk.

- Remote power-on, relight and auger prime control a heat source. Never relight a grill with an overfull firepot, and keep the lid open when relighting. Some Pit Boss controllers ignore remote power-on for safety.
- Do not rely on this display as your only alarm for flameouts or overtemperature.

## License

MIT, see [LICENSE](LICENSE).
