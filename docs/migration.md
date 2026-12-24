# From NSPanel Easy, and back

## From NSPanel Easy to this firmware

Use firmware v1.0.0 or later with NSPanel Control (the integration) v0.34.0b4 or later.

1. In the NSPanels page, make a backup (it holds the profiles and each panel's settings). The profiles keep
   working: the integration drives both firmwares from the same settings.
2. In the panel's YAML in the Device Builder, replace the NSPanel Easy `packages` by the ones of
   [examples/nspanel-woonkamer.yaml](../examples/nspanel-woonkamer.yaml), and keep what the table below lists.
   Edit the existing file: a second file for the same panel gets its own name and shows as offline. To stay on one
   release, set `firmware_ref` and the tag after every `@` to it, e.g. `v1.0.3`; `main` follows the newest build.
3. Set `sram1_as_iram: "false"` in the `substitutions`: with the old bootloader of a panel that was never flashed over
   USB with this firmware, it would not start any more. Install over Wi-Fi, then press **Upload TFT**. The integration notices the new model and switches driver; no
   new entry is needed.
4. Set the custom firmware options on the NSPanels page (theme, language and so on). The blueprint is not used.

What does not carry over: NSPanel Easy add-ons (its climate add-ons become the thermostat on the panel, set by
relay), and its own screen layouts.

### What must stay the same

The update goes to the panel over the network while it still runs NSPanel Easy, so the new YAML must find it and be
accepted by it.

| NSPanel Easy | This firmware | If it differs |
| --- | --- | --- |
| `device_name: "nspanelhall"` | `name: nspanelhall`, exactly the same (`nspanel-hall` is another device) | The Device Builder shows the panel as offline and only queues the update; actions in Home Assistant get another name |
| `wifi:` with `domain: ".example.com"` | The same `domain` in your own `wifi:` | The Device Builder looks for `<name>.local` and may not find it, e.g. across VLANs |
| `api:` > `encryption:` > `key`, or `api_encryption_key` | `api_encryption_key: !secret nspanelhall_api_key`, with the same key in `secrets.yaml`, and `addon_encryption.yaml` | The panel may refuse the update; Home Assistant asks for the new key |
| `ota_password: !secret wifi_password` | For the first update, `ota:` as below with the same password. Leave `ota:` out if you had none | The panel may refuse the update |

```yaml
wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
  domain: .example.com          # only if you had one
  # use_address: 192.168.1.50   # the panel's IP address, if it still shows as offline

ota:
  - id: !extend ota_esphome
    password: !secret wifi_password   # the old ota_password, only for the first update
```

### After the first update: the key instead of the password

With the OTA password still in the YAML, ESPHome warns `'ota' password wastes significant flash and RAM; using
'encryption' instead is recommended`. That does no harm during the first update. Once the panel runs this firmware
with `addon_encryption.yaml`, replace the password by `encryption:` and install again:

```yaml
ota:
  - id: !extend ota_esphome
    encryption:                       # uses api_encryption_key
```

- Do not only remove the password: the panel would then accept updates from anyone on the network.
- Not before the first update: firmware from before ESPHome 2026.9 cannot encrypt, and the install stops with "the
  device did not offer encryption". Then put the password back and install once more.
- The key stays the same, so nothing changes in Home Assistant. Updates from the Device Builder and from Home Assistant
  keep working, because both take the key from this YAML.

Leave out `reboot_timeout` and `safe_mode`: this firmware sets its own. `web_server` is not part of it; you can add
the block yourself, but it uses memory. Add the Bluetooth proxy after the first update has worked: it makes the update
larger.

### The panel shows as offline

"Update queued" means the Device Builder cannot reach the panel at the address from the YAML.

1. Check `name` and `domain` against the old YAML.
2. Look up the panel's IP address in Home Assistant or the router, set it as `use_address` under `wifi:`, save and
   install again. It is only the address the Device Builder uses; the panel keeps getting its address from the router.
   Remove the line afterwards, or reserve the address in the router.
3. Still offline: check that the panel is on, and that the Device Builder may reach it on TCP port 3232 (updates) and
   6053 (log and status), e.g. in the firewall between VLANs.

## Back to NSPanel Easy

1. Put NSPanel Easy's `packages` back in the YAML and install over Wi-Fi.
2. Upload NSPanel Easy's TFT (its own *Update TFT display* button or `nextion_update_url`).
3. The integration switches back to the NSPanel Easy driver by the model. Your profiles are unchanged.

## Back to the Sonoff software

Flash the backup from [installing, step 1](install.md#1-back-up-the-sonoff-firmware) over USB:
`esptool.py write_flash 0x0 nspanel-sonoff-backup.bin`. The Sonoff display software must then be restored
with Sonoff's own tools.
