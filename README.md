# luwm

luwm (low usage window manager) is a lightweight floating Wayland compositor built on [hmc](https://github.com/hmc-lib/hmc). works with waybar.

![](screenshots/luwm.png)

## install

```sh
curl -fsSL https://raw.githubusercontent.com/luwm-wm/luwm/master/install.sh | sh
```

or by hand, after installing wayland, wayland-protocols, libinput, libxkbcommon, libdrm, pixman, fontconfig, freetype, zlib and lua 5.4:

```sh
git clone https://github.com/michaelforney/wld
git clone https://github.com/hmc-lib/hmc
git clone https://github.com/luwm-wm/luwm
cd wld && make PREFIX=/usr ENABLE_INTEL=0 ENABLE_NOUVEAU=0 && sudo make PREFIX=/usr ENABLE_INTEL=0 ENABLE_NOUVEAU=0 install && cd ..
cd hmc && make PREFIX=/usr ENABLE_XWAYLAND=0 && sudo make PREFIX=/usr ENABLE_XWAYLAND=0 install && cd ..
cd luwm && make && sudo make install
cc -Os -o png tools/png.c -lz
sudo install -m755 png tools/startw tools/setwall tools/snap /usr/bin
```

run `startw` from a tty.

## keys

| key                    | action                      |
| ---------------------- | --------------------------- |
| `super + return`       | terminal                    |
| `super + d`            | launcher                    |
| `super + q`            | close window                |
| `super + shift + q`    | quit luwm                   |
| `super + shift + r`    | reload the config           |
| `super + tab`          | raise the bottom window     |
| `super + grave`        | lower the focused window    |
| `super + f`            | toggle fullscreen           |
| `super + space`        | tile or float the window    |
| `super + 1-4`          | switch workspace            |
| `super + shift + 1-4`  | send window to workspace    |
| `super + left drag`    | move                        |
| `super + right drag`   | resize                      |
| `super + middle click` | lower the window            |

## config

the config is `~/.config/luwm/config.lua`, created on first start. edits apply on save or with `super + shift + r`. if the file has an error, the previous config stays active.

```lua
luwm.border = 3
luwm.focus = "#9aa0bf"
luwm.unfocus = "#2d303d"

luwm.autostart("setwall")

luwm.key("super+Return", luwm.spawn("foot"))
luwm.key("super+w", luwm.spawn("firefox"))
luwm.key("super+q", luwm.close)
luwm.key("super+1", function() luwm.workspace(1) end)
```

| function                 | action                       |
| ------------------------ | ---------------------------- |
| `luwm.spawn(cmd)`        | a function that runs `cmd`   |
| `luwm.run(cmd)`          | run `cmd` now                |
| `luwm.autostart(cmd)`    | run `cmd` once, at startup   |
| `luwm.close`             | close the focused window     |
| `luwm.quit`              | quit luwm                    |
| `luwm.reload`            | reload the config            |
| `luwm.fullscreen`        | toggle fullscreen            |
| `luwm.tile`              | tile or float the window     |
| `luwm.raise`             | raise the bottom window      |
| `luwm.lower`             | lower the focused window     |
| `luwm.workspace(n)`      | switch to workspace `n`      |
| `luwm.send(n)`           | send the window to `n`       |

wallpaper and screenshots: `setwall image.png`, `snap shot.png`.

docs: https://luwm-wm.github.io
