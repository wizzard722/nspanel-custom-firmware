# From NSPanel Easy, and back

## From NSPanel Easy to this firmware

Use firmware v1.0.0 or later with NSPanel Control (the integration) v0.34.0b4 or later.

1. In the NSPanels page, make a backup (it holds the profiles and each panel's settings). The profiles keep
   working: the integration drives both firmwares from the same settings.
2. In the panel's YAML in the Device Builder, replace the NSPanel Easy `packages` by the ones of
   [examples/nspanel-woonkamer.yaml](../examples/nspanel-woonkamer.yaml). Keep `name`, the API key and Wi-Fi, so
   Home Assistant keeps the same device. To stay on one release, set `firmware_ref` and the tag after every `@` to it,
   e.g. `v1.0.3`; `main` follows the newest build.
3. Set `sram1_as_iram: "false"` in the `substitutions`: with the old bootloader of a panel that was never flashed over
   USB with this firmware, it would not start any more. Install over Wi-Fi, then press **Upload TFT**. The integration notices the new model and switches driver; no
   new entry is needed.
4. Set the custom firmware options on the NSPanels page (theme, language and so on). The blueprint is not used.

What does not carry over: NSPanel Easy add-ons (its climate add-ons become the thermostat on the panel, set by
relay), and its own screen layouts.

## Back to NSPanel Easy

1. Put NSPanel Easy's `packages` back in the YAML and install over Wi-Fi.
2. Upload NSPanel Easy's TFT (its own *Update TFT display* button or `nextion_update_url`).
3. The integration switches back to the NSPanel Easy driver by the model. Your profiles are unchanged.

## Back to the Sonoff software

Flash the backup from [installing, step 1](install.md#1-back-up-the-sonoff-firmware) over USB:
`esptool.py write_flash 0x0 nspanel-sonoff-backup.bin`. The Sonoff display software must then be restored
with Sonoff's own tools.
