<div align="center">

# vein

**A drop-in replacement for rofi that opens in half a millisecond**

[![Release](https://img.shields.io/github/v/release/olivrsec/vein?style=flat-square)](https://github.com/olivrsec/vein/releases/latest)
[![Written in Blood](https://img.shields.io/badge/written%20in-Blood-b3001b?style=flat-square)](https://github.com/anomalyco/blood)
[![MIT](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)

[Install](#install) • [Usage](#usage) • [vein or rofi?](#vein-or-rofi) • [Themes](#themes) • [How it works](#how-it-works) • [Build it](#build-it)

![vein with the void theme, before and after typing "ca"](docs/void.png)

</div>

vein reads your rofi config, uses your rofi themes and takes the same options. Change `rofi` to `vein` in your key bindings and your launcher looks the same, but the app list is there about 60 times sooner.

- **Apps and commands** (`drun` and `run`) open in under a millisecond.
- **Everything else in rofi works too**: window switcher, `dmenu`, `ssh`, file browser, combi, scripts and plugins. These open about twice as fast as in rofi.
- **Any `.rasi` theme** looks the way it does in rofi.
- **A few extras rofi doesn't have**: a calculator, file search, emoji, web search, a power menu, and a search that forgives typos.
- **Nothing stays running.** There's no background service, and when you start an app, vein turns into it.

## Install

Download the programs from the [latest release](https://github.com/olivrsec/vein/releases/latest) and put them in a folder that's in your `PATH`:

```sh
curl -L https://github.com/olivrsec/vein/releases/latest/download/vein-x86_64-linux.tar.gz | tar xz
install -Dm755 -t ~/.local/bin vein-x86_64-linux/vein*
```

You need a 64-bit x86 processor with AVX2, which nearly every PC since 2015 has. vein also uses a few libraries that most desktops already have.

<details>
<summary>If it says a library is missing</summary>

| | |
|---|---|
| Debian, Ubuntu | `sudo apt install libpangocairo-1.0-0 libgdk-pixbuf-2.0-0 libxkbcommon-x11-0 libxcb-util1 libxcb-ewmh2 libxcb-icccm4 libxcb-cursor0 libxcb-keysyms1 libxcb-xinerama0 libstartup-notification0 libwayland-cursor0` |
| Fedora | `sudo dnf install pango gdk-pixbuf2 libxkbcommon-x11 xcb-util xcb-util-wm xcb-util-cursor xcb-util-keysyms startup-notification libwayland-cursor` |
| Arch | `sudo pacman -S pango gdk-pixbuf2 libxkbcommon-x11 xcb-util xcb-util-wm xcb-util-cursor xcb-util-keysyms startup-notification wayland` |

</details>

> [!NOTE]
> Keep the four programs in the same folder. `vein` starts the other three when it needs them.

## Usage

Without options, vein shows your apps. Bind it to a key, for example in i3 or sway:

```
bindsym $mod+d exec --no-startup-id vein
```

Anything you do with rofi works by changing the name:

```sh
vein -show run
vein -show window
printf 'shut down\nrestart' | vein -dmenu -p 'What now?'
vein -show drun -theme Arc-Dark -show-icons
```

The options are the ones in [rofi's manual](https://davatorium.github.io/rofi/current/rofi.1/), and so are the keys. Your launch history carries over, because both use the same file.

> [!TIP]
> Old scripts that call `dmenu` can use vein as well: `ln -s ~/.local/bin/vein ~/.local/bin/dmenu`

### Extras

Start with one of these signs, right in the list of apps. If you forget them, type `?` to see them all:

![Finding a file, counting days, and the power menu](docs/extras.png)

| Type | Get |
|---|---|
| `=15% of 80` | The answer. <kbd>Enter</kbd> copies it. Also does `5 km in miles`, `100 f in c`, `sqrt(2)` and `255 in hex`. `ans` is the last result, and `=` alone lists your last sums. |
| `=today + 90 days` | Dates and times: `days until 25 dec`, `3 weeks ago`, `friday`, `time in Tokyo`. |
| `/report` | Files and folders in your home folder. <kbd>Enter</kbd> opens one, <kbd>Shift</kbd>+<kbd>Enter</kbd> its folder. With only `/` you get the ones you used last. |
| `:heart` | Emoji by name. <kbd>Enter</kbd> copies the one you pick, and the ones you use most come first. |
| `?cats` | A web search. If you type an address, such as `?github.com`, it opens that. `?yt cats` searches YouTube. There's also `w` for Wikipedia, `gh` for GitHub, `maps`, `aw` for the ArchWiki and `r` for Reddit. |
| `!` | Lock, sleep, log out, restart and shut down, as far as your system can. It asks before it closes anything. |
| `!kill firefox` | Quit a program, with all its processes. With only `!kill` you see what's running, the biggest first. It asks first, and <kbd>Shift</kbd>+<kbd>Enter</kbd> on "Yes" also stops a program that hangs. |
| `fierfox` | Firefox. If no app matches, vein lists the ones with the closest names. |

The signs work in the list of commands too, except `/`, which starts a command there. You can also open them by themselves, with `vein -show calc`, `files`, `emoji`, `web` or `power`. They can be changed in `config.rasi`, and rofi ignores this part:

```css
configuration {
    vein {
        search: "https://www.google.com/search?q=%s";
        dict: "https://en.wiktionary.org/wiki/%s"; /* a site of your own: ?dict cat */
        lock: "i3lock -c 000000"; /* also sleep, logout, restart and shutdown */
        extras: false; /* no extras at all, exactly like rofi */
    }
}
```

The file search reads your home folder each time, so there's no index that can be out of date. With 265,000 files that takes under half a second here, and the first results are there sooner. It leaves out hidden files and `node_modules`.

Emoji need a font that has them, such as Noto Color Emoji. On Wayland, copying needs `wl-copy` from wl-clipboard. On X11, a copied text lives in the program it came from, so a tiny process stays behind until you copy something else.

## vein or rofi?

If you mostly open apps and want that to be instant, use vein. If you want something that's been tested by a lot of people for over ten years, use rofi. You can have both installed.

These are medians, measured against rofi 2.0.0 on an i5-13420H laptop:

| Time until the list is on screen | rofi | vein |
|---|---:|---:|
| Apps | 26.7 ms | **0.43 ms** |
| Apps, theme with icons | 35.2 ms | **0.66 ms** |
| Commands (`run`) | 27.3 ms | **0.45 ms** |
| Apps, with extra options | 27.3 ms | **13.9 ms** |
| Window switcher | 26.5 ms | **13.4 ms** |
| `dmenu`, 200 lines | 33.4 ms | **16.7 ms** |

| Time until a key press shows its results | rofi | vein |
|---|---:|---:|
| Apps | 2.1 ms | **0.27 ms** |
| Apps, theme with icons | 3.9 ms | **3.6 ms** |
| Commands (`run`) | 2.8 ms | **0.56 ms** |
| `dmenu`, 100,000 lines | 10.7 ms | **0.7 ms** |
| `dmenu`, 100,000 lines, fuzzy and sorted | 26.5 ms | **9.3 ms** |

| Opening the app list and closing it | rofi | vein |
|---|---:|---:|
| Processor time | 35 ms | **0.7 ms** |
| Processor time, theme with icons | 94 ms | **16 ms** |
| Private memory | 5.0 MB | **0.04 MB** |
| Private memory, theme with icons | 12.5 MB | **3.5 MB** |

Where rofi is the better choice:

- **It's mature.** vein is new, and it's written in an early version of Blood, a new language.
- **It runs on more machines.** vein needs 64-bit x86, and I've only used it day to day on Void Linux with i3.
- **It supports input methods**, if your rofi was built with them. You can't type Chinese or Japanese in vein. Accent keys work.

And don't expect to notice all of this. Most screens refresh every 7 to 17 ms, so you can see the difference between 27 ms and 0.4 ms, but typing only feels different in very long lists.

<details>
<summary>How I measured</summary>

Both programs take turns on a hidden 1920×1080 display, with the same config and 78 apps. The clock starts when the program is launched and stops when the right pixels are on that display. Processor time includes what the display server does. The first start after you change your theme or apps isn't in the table: vein has to draw everything once, which takes about 80 ms.

`tools/bench.sh` runs the same measurements on your machine.

</details>

## Themes

vein uses the theme in `~/.config/rofi/config.rasi`, and rofi doesn't have to be installed for that. rofi's own themes come with rofi, though, so to use one without it you need to copy the file.

![vein with two of rofi's own themes](docs/themes.png)

The drawing is done by rofi's own code, so themes come out the same. I compared screenshots after every key press with all 33 themes that come with rofi and with 20 from [adi1090x/rofi](https://github.com/adi1090x/rofi).

The black theme in the first picture is included. To use it:

```sh
install -Dm644 -t ~/.config/rofi/themes vein-x86_64-linux/themes/void.rasi
echo '@theme "void"' >> ~/.config/rofi/config.rasi
```

## How it works

rofi builds its window from scratch on every start. vein saves the finished picture as the exact messages the display server needs. Opening is then a matter of logging in to the server and sending that file. Meanwhile vein checks that your apps, theme and history are still the same, and redraws if they aren't.

| Program | What it does |
|---|---|
| `vein` | Shows the lists of apps and commands. It's written in Blood, talks to the X server directly and never uses the heap. |
| `vein-index` | Reads your apps and commands when something about them has changed, and once a day. |
| `vein-theme` | Reads the theme with rofi's own code. It also draws the elaborate ones while the window is open. |
| `vein-modes` | Does everything else. This is all of rofi, with a faster search, and with the slow parts of its start cached or left until they're needed. |

When you press a key that `vein` has no answer to, such as <kbd>Ctrl</kbd>+<kbd>Tab</kbd> to switch modes, `vein-modes` takes over with your search and selection in place. On Wayland it does all the work.

vein keeps its files in `~/.cache/vein`, and you can delete them at any time. If you change an app's name in its `.desktop` file, it can take up to a day to show.

## Build it

You need Blood 0.0.25, Clang, GNU ld 2.43 or newer, flex, bison, pkg-config, musl's headers and `libc.a`, and the development files of the libraries above. The scripts `theme/build.sh` and `modes/build.sh` list those by name.

```sh
git clone https://github.com/olivrsec/vein
cd vein
BLOOD_MUSL_SYSROOT=/usr/lib/musl ./build.sh
```

`BLOOD_MUSL_SYSROOT` is the folder with musl's `include` and `lib` in it.

`blood test` runs the unit tests. The scripts in `tools` try the whole program. They press keys and start apps, so `tools/box.sh` shuts them in with a hidden display, away from your screen, network and files. That needs Xvfb and bubblewrap.

- `all.py` runs the ones that press keys at the same time, except the one for Wayland.
- `modes.py` plays the same 49 scenes in rofi and vein, then compares the pictures, output and started programs.
- `compare.py` does that for themes.
- `extras.py` tries the calculator, files, emoji, web search, power menu, typos, accents and keyboard layouts, and types very fast to check that no key gets lost.
- `wayland.py` tries vein on Wayland, in a sway without a screen.
- `calc_test.sh` tests the calculator by itself.
- `search_test.sh` compares vein's search with rofi's on random text.
- `rubbish.py` types rubbish into every list. It's best run with a `vein-modes` built with `CC="clang -g -fsanitize=address,undefined"`, which catches mistakes with memory.
- `stress.py` and `damage.py` try to break vein with damaged files, missing folders and random keys.

## Thanks

vein would be a lot less without [rofi](https://github.com/davatorium/rofi). Its code is in `vendor/rofi`, unmodified and under its own [MIT license](vendor/rofi/COPYING).
