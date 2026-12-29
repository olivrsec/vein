# vein

vein is an app launcher for X11 that opens in about 0.4 ms. It does the job of `rofi -show drun`, reads the same config file and uses the same themes. It's written in [Blood](https://github.com/anomalyco/blood).

![vein with the void theme, before and after typing "ca"](docs/void.png)

It's only an app launcher. If you use rofi to switch windows, run scripts or make menus, keep rofi. The two get along fine side by side and even share their launch history.

## Compared with rofi

Measured against rofi 2.0.0 on an i5-13420H laptop with Void Linux and 78 apps. Both used the same config and took turns on a hidden 1920×1080 display. Times are medians.

| | rofi | vein |
|---|---|---|
| **Plain theme** ([void](themes/void.rasi)) | | |
| Start until the list is on screen | 26.8 ms | 0.40 ms |
| Key press until new results show | 2.2 ms | 0.27 ms |
| Processor time to open and close | 28.5 ms | 0.55 ms |
| Private memory while open | 5.0 MB | 0.04 MB |
| **Theme with icons** (gruvbox-dark) | | |
| Start until the list is on screen | 34.6 ms | 0.60 ms |
| First key press until new results show | 3.7 ms | 4.6 ms |
| Processor time to open and close | 92 ms | 19 ms |
| Private memory while open | 8.9 MB | 3.5 MB |

A few things to know about these numbers:

- Most screens refresh every 7 to 17 ms, so you can see the difference in opening time. You won't notice the one between 0.4 and 0.6 ms, or between 2 ms and 0.3 ms per key.
- Processor time includes the work done by the display server.
- With an elaborate theme, a helper program starts together with the window. The benchmark presses its first key 20 ms after opening, while the helper is still getting ready, and that's why rofi is faster there.
- vein opens from a picture it saved earlier. After you change the theme, the first start has to make that picture and takes about 80 ms.

### Features

| | rofi | vein |
|---|---|---|
| App launcher (`drun`) | yes | yes |
| Themes (`.rasi`) and icons | yes | yes, except fake transparency |
| Search settings (`matching`, `sort`...) | yes | yes |
| Key bindings from the config | yes | yes, for what vein can do |
| Several monitors | yes | yes, opens where the mouse is |
| Window switcher, `run`, `ssh`, file browser, combi | yes | no |
| `dmenu` mode, scripts and plugins | yes | no |
| Command-line options (`-theme`, `-show`...) | yes | no |
| Going back through earlier searches | yes | no |
| App actions, such as "New private window" | yes | no |
| Starting apps through D-Bus | yes | no, it runs their command |
| Input methods (for Chinese, Japanese...) | yes | no, but accent keys work |
| Wayland | yes | no |
| Processors | many | 64-bit x86 with AVX2 |
| Age | since 2012 | new, and Blood itself is an early version |

## Install

There are no ready-made packages yet, so you have to build it. You need:

- Blood 0.0.25, Clang, and GNU ld 2.43 or newer
- flex, bison, pkg-config, and the development files of Pango, gdk-pixbuf, fontconfig and xkbcommon
- musl's headers and `libc.a`

```sh
git clone https://github.com/olivrsec/vein
cd vein
BLOOD_MUSL_SYSROOT=/usr/lib/musl ./build.sh
install -Dm755 -t ~/.local/bin bin/vein bin/vein-index bin/vein-theme
```

`BLOOD_MUSL_SYSROOT` is the folder that has musl's `include` and `lib` in it. On Void the `musl-bootstrap` package has them, in `/usr/lib/musl`. I've only built vein on Void, so other distributions may need small changes.

The three programs have to stay in the same folder. Then bind `vein` to a key. In i3:

```
bindsym $mod+d exec --no-startup-id vein
```

## Themes

vein uses the theme named in `~/.config/rofi/config.rasi`. rofi doesn't have to be installed.

![vein with two of rofi's own themes](docs/themes.png)

The part that draws themes is rofi's own code, unmodified, with vein in place of the screen. All 33 themes that come with rofi look the same in both, and so did 20 I tried from [adi1090x/rofi](https://github.com/adi1090x/rofi). I compared screenshots after every key.

Simple themes get a shortcut: vein draws them itself, which is where the fastest times above come from. Before it does that, it checks its drawing against rofi's code, and it only takes the shortcut if they look the same. To see why a theme didn't qualify, delete `~/.cache/vein/first` and run `VEIN_WHY=1 vein`.

Two things don't work. `transparency: "screenshot"` and `"background"` show black, and the buttons that switch modes do nothing. Real transparency should work with a compositor, but I haven't tested it.

To use the black theme from the first picture:

```sh
install -Dm644 themes/void.rasi ~/.config/rofi/themes/void.rasi
```

Then put `@theme "void"` at the end of `~/.config/rofi/config.rasi`.

## How it works

rofi builds its window from scratch every time. vein saves the finished drawing instructions, so opening is: log in to the display server, send the saved file, and check that no app folder, theme file or launch count has changed since. If something has, it redraws a moment later.

- `vein` is the launcher. It talks to the X server directly and never allocates memory from the heap. When you start an app, vein turns into that app instead of staying around.
- `vein-index` reads your `.desktop` files. It runs when an app folder changes, and once a day.
- `vein-theme` is the part built from rofi. It reads the theme when one of its files changes, and once a day. With an elaborate theme it also runs while the window is open.

The cursor stops blinking after ten seconds, and from then on vein uses no processor time until you press a key.

## Good to know

- If you edit a `.desktop` file by hand, its new command works at once. A new name can take up to a day to show, or until something in that folder is added, removed or renamed.
- vein keeps its files in `~/.cache/vein`. You can delete them at any time.
- The launch history is rofi's, in `~/.cache/rofi3.druncache`.

## Tests

`blood test` runs the unit tests. The scripts in `tools` test the whole program on a hidden display, so start `tools/display.sh` first:

- `tools/compare.py` compares vein with rofi, theme by theme and key by key.
- `tools/stress.py` tries to break it with damaged files, missing folders, twelve copies started at once and random keys.
- `tools/bench.sh` measures what's in the table above.

## Licence

vein is under the [MIT licence](LICENSE). `vendor/rofi` holds code from [rofi](https://github.com/davatorium/rofi) and libnkutils, which is also MIT and belongs to their authors: see [vendor/rofi/COPYING](vendor/rofi/COPYING).
