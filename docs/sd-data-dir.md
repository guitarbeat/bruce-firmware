# Optional SD / LittleFS data directory (`sdDataDir`)

Addresses [BruceDevices/firmware#2162](https://github.com/BruceDevices/firmware/issues/2162).

## Default (unchanged)

`sdDataDir` defaults to empty. Bruce keeps today’s layout: `/BrucePCAP`, `/BruceRFID`, `/BruceIR`, … at the filesystem root (SD and LittleFS).

Bruce reads and writes its current settings at `/bruce.conf` and `/brucePins.conf`. The root `bruce.conf` tells Bruce where to find the data folders at boot.

## Nest data under a folder

Set `sdDataDir` to a path such as `/Bruce` (or `/device/bruce`). New *data* writes resolve through `BruceConfig::dataPath()`:

| Legacy data path | With `sdDataDir=/Bruce` |
| --- | --- |
| `/bruce.conf` | `/bruce.conf` (unchanged; holds the `sdDataDir` key) |
| `/BrucePCAP/handshakes` | `/Bruce/BrucePCAP/handshakes` |
| `/BruceRFID/...` | `/Bruce/BruceRFID/...` |
| `/Bruce/Terminal/...` | `/Bruce/Terminal/...` (not `/Bruce/Bruce/Terminal`) |

Use an absolute path of up to 64 bytes. Bruce creates missing parent directories when the setting is applied or loaded, and when an SD card is mounted.

## How to set

- **UI:** Config → System → Advanced → SD Data Dir (leave empty for root)
- **Serial:** `settings sdDataDir /Bruce` · clear with `settings sdDataDir root` or `settings sdDataDir .`
- **File:** `"sdDataDir": "/Bruce"` in `/bruce.conf`

## Paths outside the data directory

- **Themes** — path is whatever the user picks in the theme file browser (`themeFile` in conf)
- **Boot assets** — `/boot.jpg`, `/boot.gif`, `/boot.wav` stay at FS root by convention
- **Scripts lookup** — still probes `/scripts` first, then `dataPath("BruceScripts")` / `dataPath("BruceJS")`
- **Wordlists** — `/wordlists` stays at root

## App Store

With a custom data directory, Bruce resolves the App Store's absolute
`/BruceAppStore` and `/BruceJS` paths under that directory. Move existing
store data into the corresponding folder there. Themes use explicit paths.

## Shared IR library

On SD, the custom IR file picker starts in `/Shared/ir` when it exists.
Otherwise it opens the Bruce IR recordings folder. Use the folder browser to
reach recordings from the shared library. LittleFS uses the Bruce recordings path.

## Migration

Existing data stays in its current folders. Copy it into the new location if you want Bruce to locate it there. If root configuration is missing, Bruce can read settings from `/Bruce` or `/bruce` left by early builds of this feature. Configuration saves use the root paths.

## Compatibility

Opt-in only. Devices that never set `sdDataDir` behave exactly as before.
