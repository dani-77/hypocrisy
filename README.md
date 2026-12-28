<p align="center"><img src="assets/logo.png" width="280" alt=""></p>

# Hypocrisy

A desktop shell for Xorg, Wayland (experimental) and [wmd77](https://github.com/d77void/wmd77), in pure
Qt 6: one executable, with its QML built in. It takes its looks from
[ATG](https://github.com/d77void/ATG), without Quickshell.

Work in progress. So far:

- a bar on each monitor, with the launcher, the workspaces, the clock, CPU,
  memory, volume, network, battery, tray and the session menu. Click the volume to mute it, or drag it up or down to
  change it, click the network to open `nmtui`, and click the battery to
  change the power profile;
- a system monitor, with the processes using the most CPU or memory. Click the
  CPU or the memory to open it;
- a sound panel, to choose the output and the microphone and set the volume of
  each program. Right click the volume to open it;
- notifications, with a history. Click the bell to open it, or right click it so
  that only urgent ones appear on the screen;
- a calendar. Click the clock to open it, and use the arrows or the wheel to
  change the month;
- an application launcher that also calculates: type `15% * 80` or `sqrt(2)`, and
  Enter copies the result. It also finds the screen lock, suspend and the menus
  of the shell;
- a dashboard with the system, the weather, the music, the network and the
  session;
- a music picker that plays albums in cmus, and controls for any other player
  with MPRIS, such as a browser. `hypocrisy music play-pause` goes to the one
  playing, or to the one that played last;
- a settings panel, over a small text file;
- a session menu: lock, suspend, restart, shut down and log out;
- a volume, brightness and power profile overlay, which also warns when the
  battery is at 10, 5 and 3%, or as set. The last one stays until it is plugged in;
- the wallpaper, with a picker and colors to match, or a backdrop without one.

## Requirements

- Qt 6.8 or newer (`qt6-base`, `qt6-declarative`, and `qt6-svg` for the icons)
  and libxcb
- For Wayland: layer-shell-qt and libwayland, needed to build it too, with
  wayland-scanner and wayland-protocols
- UPower and NetworkManager, for the battery and the network
- Optional: power-profiles-daemon 0.20 or newer, for the power profiles
- cmus for the music, and `ffprobe` to read the tags of the albums. With tmux
  or screen, cmus starts in a session named `cmus`; otherwise it runs hidden
  until the X session ends
- `pactl`, for the volume
- [Amorphis](https://github.com/dani-77/amorphis), to lock the screen
- JetBrainsMono Nerd Font, for the icons
- Optional: [Matugen](https://github.com/InioX/matugen) 4, for the wallpaper
  colors, and `qt6-imageformats` for WebP
- To build: CMake and pkg-config

Suspend, restart and shut down use `loginctl`, or passwordless `sudo` where
there is none. Brightness needs write access to
`/sys/class/backlight/*/brightness`, or `brightnessctl`.

### FreeBSD

Experimental, tried on FreeBSD 14.5. The CPU, memory, network, volume and
brightness come from the base system, so NetworkManager, `pactl` and
`brightnessctl` are not needed. From packages: `qt6-base`, `qt6-declarative`,
`qt6-svg`, `qt6-wayland`, `plasma6-layer-shell-qt`, `upower`,
`nerd-fonts-jetbrainsmono`, `ca_root_nss` and `noto-emoji` for the weather, and
`cmake-core`, `pkgconf` and `wayland-protocols` to build.

- D-Bus has to be running (`dbus_enable="YES"`) for the battery.
- The CPU temperature needs `coretemp` or `amdtemp` loaded.
- Suspend, restart and shut down work for users in the `operator` group, or with
  passwordless `sudo`. Brightness needs access to `/dev/backlight`.
- The network button opens `nmtui`, which FreeBSD does not have: provide a
  program with that name.
- There is no sound panel.
- Matugen and power-profiles-daemon have no package.

## Build

```
cmake -B build
cmake --build build
./build/hypocrisy
```

`ctest --test-dir build` runs the tests.

## Settings

`hypocrisy settings open`, Settings in the dashboard, or the launcher. Everything
applies at once, and the arrow next to a setting puts it back.

They are kept in `~/.config/hypocrisy/hypocrisy.conf`, which only has what is not
the default. It can be edited while the shell runs, or copied to another
computer:

```ini
[bar]
clock=24
cpu=false

[notifications]
corner=bottom-right
seconds=8

[weather]
location=Porto
```

| Setting | Values |
| --- | --- |
| `appearance/corners` | `auto`, `round`, `square` |
| `appearance/iconTheme` | a theme; without it, the one set for GTK 3 |
| `bar/weather`, `cpu`, `memory`, `volume`, `network`, `battery` | `true`, `false` |
| `bar/clock` | `auto`, `24`, `12` |
| `calendar/firstDay` | `auto`, `monday`, `sunday` |
| `notifications/enabled` | `true`, `false` |
| `notifications/seconds` | 2 to 30; 5 by default |
| `notifications/banners` | how many at the same time, 1 to 8; 4 by default |
| `notifications/corner` | `top-left`, `top-right`, `bottom-left`, `bottom-right` |
| `battery/low`, `battery/critical` | percent; 10 and 3 by default |
| `weather/location` | a place; without it, wttr.in guesses it from the IP address |
| `programs/terminal` | for `nmtui` and terminal programs; without it, the first of `st`, `alacritty`, `kitty`, `xfce4-terminal`, `terminator`, `wezterm`, `xterm` and `foot` |
| `folders/music` | without it, the XDG music directory. Albums in the library of cmus are always listed |
| `folders/wallpapers` | without it, `~/Wallpaper` |

An environment variable set before the shell starts wins over the file, and the
panel says so: `TERMINAL`, `HYPOCRISY_ICON_THEME`, `HYPOCRISY_MUSIC_DIR`,
`HYPOCRISY_WALLPAPER_DIR`, `HYPOCRISY_WEATHER_LOCATION` and
`HYPOCRISY_NOTIFICATIONS` (`0` to leave them to another program).

## wmd77

wmd77 does not reserve space for the bar by itself. In `config.toml`:

```toml
[bar]
enable = false
reserve_top = 48
```

The launcher goes in `[apps]`:

```toml
[apps]
launcher = "hypocrisy launcher toggle"
```

Other key bindings run `hypocrisy` with a command for the running shell, for example:

```toml
[[bind]]
key = "M-x"
action = "spawn"
arg = "hypocrisy session toggle"

[[bind]]
key = "M-c"
action = "spawn"
arg = "hypocrisy settings toggle"

[[bind]]
key = "M-y"
action = "spawn"
arg = "hypocrisy wallpaper toggle"

[[bind]]
key = "XF86AudioRaiseVolume"
action = "spawn"
arg = "hypocrisy volume up"
```

`hypocrisy --help` lists them all.

## Whiplash

In the X11 session of [Whiplash](https://github.com/dani-77/whiplash), the bar
reserves its own space on each monitor.

In its Wayland session there is nothing to set up either.

## Openbox

The bar reserves its own space and shows the desktops of Openbox. Start it in
`~/.config/openbox/autostart`:

```sh
hypocrisy &
```

Key bindings go inside `<keyboard>` in `~/.config/openbox/rc.xml`, for example:

```xml
<keybind key="W-space">
  <action name="Execute"><command>hypocrisy launcher toggle</command></action>
</keybind>
<keybind key="W-x">
  <action name="Execute"><command>hypocrisy session toggle</command></action>
</keybind>
<keybind key="W-c">
  <action name="Execute"><command>hypocrisy settings toggle</command></action>
</keybind>
<keybind key="XF86AudioRaiseVolume">
  <action name="Execute"><command>hypocrisy volume up</command></action>
</keybind>
```

`openbox --reconfigure` applies them.

## Wayland

Experimental. With `WAYLAND_DISPLAY` set, Hypocrisy runs on Wayland. The
compositor needs `wlr-layer-shell`, and `ext-workspace-v1` for the workspaces.
Tried with Whiplash, [wasp](https://github.com/dani-77/wasp),
[spitfire](https://github.com/dani-77/spitfire) and
[sway](https://swaywm.org) 1.12.

## Compositor

The bar and the menus have rounded corners while a compositor such as picom is
running, or on Wayland, and square ones otherwise. They change as soon as it starts or stops.

## Without OpenGL

Where OpenGL does not work, such as in some virtual machines, Hypocrisy draws
without the graphics card. `QT_QUICK_BACKEND=software` makes it do so anywhere,
with less memory. Qt Quick programs opened from the launcher get it too.

## Sound

The volume is only in the bar while a sound server is running. Hypocrisy does
not start one: PulseAudio could take the sound card from PipeWire. If the volume
is missing, start the server with the session, before Hypocrisy. For PulseAudio:

```sh
pulseaudio --start
```

With PipeWire, `pipewire-pulse` has to run too. The volume appears a few seconds
after the server starts. FreeBSD needs none of this.

## Tray

Programs with a StatusNotifier icon appear left of the CPU. Left click activates
the program, middle click runs its secondary action, right click opens its menu
and the wheel is passed on. Old XEmbed icons are not supported.

Many programs only look for a tray when they start, so start them after
Hypocrisy.

## Notifications

Only one program can show the notifications. While another one is running, such
as dunst or mako, Hypocrisy leaves them to it, and takes over when it quits. To
use those of Hypocrisy, remove the other one from where it starts. To keep the
other one, turn off Show notifications in the settings, so that it does not
matter which one starts first.

## Wallpaper

Theme mix sets how much of the wallpaper's colors goes into the shell. The
palette (`~/.cache/d77/palette.json`) and the mix (`~/.config/d77/theme-mix`)
are shared with ATG.
