# Coroner

Rounded display corners for macOS. Coroner draws a small black mask
at each enabled corner. Clicks pass through to the app underneath. There is no
Dock icon, menu extra, or settings window.

Coroner uses Apple's private SkyLight framework. The build targets macOS 13+
and has been tested on macOS 27.3 on Apple Silicon. Apple can change these
interfaces between releases. The SDK needs to include the SkyLight linker stub.

## Homebrew

After the first release, install the signed binary and start it at login.

```sh
brew install mishamyrt/tap/coroner
brew services start coroner
brew services info coroner
```

Run these commands **without sudo** in your macOS user session. Coroner needs
access to your desktop. For a one-off run, use `brew services run coroner`
instead of `start`. Stop it with `brew services stop coroner` before running
a separate copy from Terminal.

The service starts with built-in defaults if there is no configuration file.
To copy the packaged example without replacing your settings, run

```sh
mkdir -p ~/.config/coroner
cp -n "$(brew --prefix coroner)/share/coroner/config.example.json" ~/.config/coroner/config.json
coroner --check --config ~/.config/coroner/config.json && brew services restart coroner
```

The service inherits its environment from launchd. An `XDG_CONFIG_HOME` set
only in your shell will not change the service's configuration path. See
`$(brew --prefix)/var/log/coroner.log` for startup errors.

## Build and run

Install Apple's Command Line Tools with `xcode-select --install` if needed.
Build with the system compiler and run from a Terminal in a logged-in GUI session.

```sh
make
./build/coroner
```

With no config file, all displays get four continuous corners with a radius
of 32 points (the default setting is 16). Press Ctrl-C to quit. To try the
MacBook example, run `./build/coroner --config config.example.json`. On the
built-in display the example starts the upper corners 32 points below the
top edge and disables all corners in full screen.

## Configuration

Coroner reads `~/.config/coroner/config.json`. An absolute `XDG_CONFIG_HOME`
replaces `~/.config`. Use `--config FILE` to choose another path.
An explicit file must exist. To start from the example without overwriting an
existing configuration, run

```sh
dir="${XDG_CONFIG_HOME:-$HOME/.config}/coroner"
mkdir -p "$dir"
cp -n config.example.json "$dir/config.json"
./build/coroner --check
```

For the lightest setup on a MacBook with rounded upper corners, use just

```json
{
  "radius": 16,
  "builtIn": { "topLeft": 0, "topRight": 0 }
}
```

| Key | Values | Effect |
| --- | --- | --- |
| `radius` | 0–256 | Sets all four radii. Zero disables them. |
| `topLeft`, `topRight`, `bottomLeft`, `bottomRight` | 0–256 | Overrides the radius for that corner, including zero. |
| `curve` | `"continuous"` or `"circular"` | Smooth Bézier curve or quarter circle. |
| `topInset` | 0–256, `"menuBar"`, or `"safeArea"` | Moves both top corners down by a fixed offset, the menu bar height, or the top safe area. Defaults to zero. |

Each radius unit equals two logical points on every display. For example,
`"radius": 16` draws a 32-point radius. This also applies to per-corner and
full-screen overrides. Numeric `topInset` values are in logical points and
stay unchanged. The JSON reader accepts the keys and
values documented here and rejects duplicate keys. The menu bar offset uses
the height reported by SkyLight, with a fallback of 24 points. `safeArea`
estimates the camera inset from the built-in display shape and menu height.
It returns zero on external displays. Use a numeric offset for precise placement.
An inset moves the masks only. The area above them stays visible.

### Per-display and full-screen profiles

Run `./build/coroner --list-displays` to find display UUIDs. Replace the sample
UUID below with one from the list.

```json
{
  "radius": 16,
  "external": { "radius": 20 },
  "displays": {
    "8E2DF293-8F90-4CB0-806D-7F36496DA3B1": {
      "curve": "circular",
      "fullscreen": { "radius": 0 }
    }
  }
}
```

Coroner applies the root settings first, then `builtIn` or `external`, then the
matching entry in `displays`. For full screen, it applies the nested `fullscreen`
settings in the same order on top of the desktop settings. Each new `radius`
resets all four corners before individual values in that profile take effect.

When a `fullscreen` profile exists, Coroner listens for Space changes and
asks SkyLight for the type of the current Space on each display. Maximizing a
window in a normal desktop Space leaves the desktop profile active. Omit
`fullscreen` to skip this check entirely. Masks may appear in screenshots
and screen recordings.

### Live changes

Start in the background and keep the PID in the same shell.

```sh
./build/coroner &
pid=$!
```

After editing the JSON, use `./build/coroner --check && kill -HUP "$pid"`.
A failed reload keeps the last valid settings. Send `kill -USR1 "$pid"` to hide
or show the corners and `kill "$pid"` to quit.

## Resource use and tests

Coroner uses C, SkyLight, Core Graphics, Core Foundation and libdispatch.
Each enabled corner gets one window sized to the radius, rendered once at
the display's backing scale. Unchanged windows are reused. The main run loop
waits for system notifications and signals. There is no polling, animation,
periodic timer, screen capture or enumeration of other apps' windows.

- `make test` checks JSON parsing, profile resolution, screen coordinates,
  rendered mask pixels, command-line behavior and Homebrew formula generation.
  Formula tests require Python 3 and Ruby.
- `make test-windows` requires a GUI session. It briefly creates four test
  windows, reads back their pixels and window tags, and checks reuse after
  one corner changes. Only this test binary captures its own windows.
- `make measure` briefly runs Coroner with your default config. A separate
  process waits two seconds for startup, then samples CPU time and package
  idle wakeups over ten seconds. Keep the desktop idle during the sample.
  The final physical footprint and resident set size (RSS) refer to the
  Coroner process only. RSS includes shared pages. WindowServer costs are
  outside these measurements.
- To measure a specific profile after building the helper, run
  `./build/measure ./build/coroner --config config.example.json`.

See [Release instructions](CONTRIBUTING.md) for signing and publishing to the tap.

## License

[MIT](LICENSE)
