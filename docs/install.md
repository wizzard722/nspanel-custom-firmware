# Installing

What you need: a Sonoff NSPanel (EU), a 3.3 V USB serial adapter for the first flash, Home Assistant with the
ESPHome Device Builder, and [nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration).

## 1. Back up the Sonoff firmware

Open the panel (four screws at the back), connect the adapter to 3V3, GND, TX, RX and hold GPIO0 to GND while
powering it. Then:

```
esptool.py --port /dev/ttyUSB0 read_flash 0x0 0x400000 nspanel-sonoff-backup.bin
```

Keep that file: it is the only way back to the Sonoff software.

## 2. The device configuration

Copy [examples/nspanel-woonkamer.yaml](../examples/nspanel-woonkamer.yaml) into the Device Builder and change
`name` and `friendly_name`. Add to `secrets.yaml`:

```yaml
wifi_ssid: "your network"
wifi_password: "your password"
nspanel_woonkamer_api_key: "32 random bytes, base64"   # e.g. openssl rand -base64 32
```

Without Wi-Fi in the file (see [examples/nspanel-setup-on-panel.yaml](../examples/nspanel-setup-on-panel.yaml))
the panel opens the hotspot `<name>-setup` and shows how to choose a network.

To stay on one release, set `firmware_ref` to its tag (e.g. `v1.0.8`) and use the same tag after `@` in the
`packages` lines. With `main` the panel follows the newest build.

## 3. First flash

Install over USB from the Device Builder (*Install* > *Plug into this computer*), with GPIO0 held to GND at
power-on. From then on, updates go over Wi-Fi.

## 4. The display

The Sonoff display software must be replaced once. In Home Assistant open the panel's device page and press
**Upload TFT**; the ESPHome log shows the progress in percent, and the panel shows its boot screen when done (about 2-4 minutes). If the first upload from the Sonoff
screen fails, upload NSPanel Easy's small `nspanel_blank.tft` first (set its URL as `tft_url`), then this one.

## 5. Home Assistant

Home Assistant finds the panel through ESPHome. Add it in **NSPanel Easy** (*Settings* > *Devices & services*);
the integration sees the custom firmware by its model and drives it. Choose a profile, and set the custom firmware
options (theme, language, brightness, night, timer, thermostat, alarm) on the NSPanels page.

**Temperature:** the panel warms its own sensor. Once it hangs in place and has been connected to Home Assistant for
10 minutes, switch its power off for at least 75 minutes and on again; an hour later it has measured this and corrects
it (number *Self-heating*). Leave the heating as it is during that hour. What remains, e.g. from a cold outside wall,
goes in *Temperature offset*.

## Power use with Powercalc

The NSPanel has no power meter. [Powercalc](https://docs.powercalc.nl) can estimate its use from the light entity
"Display" (firmware 1.0.7) and the relays, with the
[measured profile](https://library.powercalc.nl/profiles/sonoff/nspanel-eu) in its library:

1. *Settings* > *Devices & services* > *Powercalc*, add an entry and choose **Virtual power (library)**.
2. Source entity: the light "Display" of the panel.
3. Powercalc does not know this firmware's model: uncheck **Confirm model** if it suggests one, and choose manufacturer
   **Sonoff**, model **NSPanel-EU**.
4. Choose Relay 1 and Relay 2 of the panel, and fill in what the connected lamps use, or 0 to leave them out.

The profile gives 1.16 W with the display off and 1.1 to 1.88 W with it on, plus 0.3 W for each relay that is on. It was
measured with other firmware; the Bluetooth proxy may use more.

## Updates

- **Firmware**: from the NSPanels page, per panel or for several at once (the Device Builder builds each).
- **Display**: by itself, about a minute after the panel has started with new firmware. The panel needs internet for
  it, or a `tft_url` on the local network; switch it off with **Automatic TFT update** on the device page. By hand:
  the **Upload TFT** button, or the `upload_tft` action; the panel keeps working on its relays
  while the display updates.
