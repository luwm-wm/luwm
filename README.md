# luwm

luwm (low usage window manager) is a lightweight floating Wayland compositor built on [hmc](https://github.com/hmc-lib/hmc). works with waybar.

![](screenshots/luwm.png)

## install

install git, make, a C compiler, wayland, wayland-protocols, libinput, libxkbcommon, libdrm, pixman, fontconfig, freetype and zlib with your package manager, then build [wld](https://github.com/michaelforney/wld), [hmc](https://github.com/hmc-lib/hmc) and luwm:

```sh
git clone https://github.com/hmc-lib/hmc
git clone https://github.com/luwm-wm/luwm
cd hmc && make ENABLE_XWAYLAND=0 && sudo make install && cd ..
cd luwm && make && sudo make install
cc -Os -o png tools/png.c -lz
sudo install -m755 png tools/startw tools/setwall tools/snap /usr/local/bin
```

run `startw` from a tty.

## keys

| key                    | action                      |
| ---------------------- | --------------------------- |
| `super + return`       | terminal (`$TERMINAL`)      |
| `super + d`            | launcher (`$MENU`)          |
| `super + q`            | close window                |
| `super + shift + q`    | quit luwm                   |
| `super + tab`          | raise the bottom window     |
| `super + grave`        | lower the focused window    |
| `super + f`            | toggle fullscreen           |
| `super + 1-4`          | switch workspace            |
| `super + shift + 1-4`  | send window to workspace    |
| `super + left drag`    | move                        |
| `super + right drag`   | resize                      |
| `super + middle click` | lower the window            |

## config

`~/.config/luwm/env`:

```
LUWM_BORDER=3
LUWM_FOCUS=3d6fa3
LUWM_UNFOCUS=253e5b
TERMINAL=foot
MENU=dmenu_run
```

`~/.config/luwm/keys` runs on `super + x` with `x` (or `S-x` with shift):

```sh
case $1 in
w) exec firefox ;;
esac
```

wallpaper and screenshots: `setwall image.png`, `snap shot.png`.

docs: https://luwm-wm.github.io
