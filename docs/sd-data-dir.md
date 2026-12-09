# Optional SD / LittleFS data directory (`sdDataDir`)

Addresses [BruceDevices/firmware#2162](https://github.com/BruceDevices/firmware/issues/2162).

## Default (unchanged)

`sdDataDir` defaults to empty. Bruce keeps today’s layout: `/BrucePCAP`, `/BruceRFID`, `/BruceIR`, … at the filesystem root (SD and LittleFS).

`bruce.conf` and `brucePins.conf` **always stay at the filesystem root**. They are the stable locator; nesting them under a custom folder breaks SD sync (`copyToFs` is basename-only) and reboot discovery.

## Nest data under a folder

Set `sdDataDir` to a path such as `/Bruce` (or `/device/bruce`). New *data* writes resolve through `BruceConfig::dataPath()`:

| Legacy data path | With `sdDataDir=/Bruce` |
| --- | --- |
| `/bruce.conf` | `/bruce.conf` (unchanged; holds the `sdDataDir` key) |
| `/BrucePCAP/handshakes` | `/Bruce/BrucePCAP/handshakes` |
| `/BruceRFID/...` | `/Bruce/BruceRFID/...` |
| `/Bruce/Terminal/...` | `/Bruce/Terminal/...` (not `/Bruce/Bruce/Terminal`) |

Parent directories are created recursively when the setting is applied.

## How to set

- **UI:** Config → System → Advanced → SD Data Dir (leave empty for root)
- **Serial:** `settings sdDataDir /Bruce` · clear with `settings sdDataDir root` or `settings sdDataDir .`
- **File:** `"sdDataDir": "/Bruce"` in `/bruce.conf`

## Exceptions (not relocated by `sdDataDir`)

- **Themes** — path is whatever the user picks in the theme file browser (`themeFile` in conf)
- **Boot assets** — `/boot.jpg`, `/boot.gif`, `/boot.wav` stay at FS root by convention
- **Scripts lookup** — still probes `/scripts` first, then `dataPath("BruceScripts")` / `dataPath("BruceJS")`
- **Wordlists** — `/wordlists` stays at root

## Migration

Existing capture folders are **not** auto-moved. Copy or re-save as needed. FAT32 has no symlinks. If an older dogfood build left a nested `/Bruce/bruce.conf`, boot still prefers `/bruce.conf` and rewrites the root copy on the next save.

## Compatibility

Opt-in only. Devices that never set `sdDataDir` behave exactly as before.
