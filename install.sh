#!/bin/sh
# install luwm
set -e

S=sudo
[ "$(id -u)" = 0 ] && S=

say() { printf '==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

say "installing dependencies"
if command -v pacman >/dev/null; then
	$S pacman -S --needed --noconfirm base-devel git wayland wayland-protocols \
		libinput libxkbcommon libdrm pixman fontconfig freetype2 zlib lua
elif command -v apt-get >/dev/null; then
	$S apt-get install -y build-essential git pkg-config libwayland-dev libwayland-bin \
		wayland-protocols libinput-dev libxkbcommon-dev libdrm-dev libpixman-1-dev \
		libfontconfig-dev libfreetype-dev libudev-dev zlib1g-dev liblua5.4-dev
elif command -v xbps-install >/dev/null; then
	$S xbps-install -Sy base-devel git pkg-config wayland-devel wayland-protocols \
		libinput-devel libxkbcommon-devel libdrm-devel pixman-devel fontconfig-devel \
		freetype-devel eudev-libudev-devel zlib-devel lua54-devel
elif command -v dnf >/dev/null; then
	$S dnf install -y gcc make git pkgconf wayland-devel wayland-protocols-devel \
		libinput-devel libxkbcommon-devel libdrm-devel pixman-devel fontconfig-devel \
		freetype-devel systemd-devel zlib-devel lua-devel
else
	say "unknown package manager, install the dependencies yourself"
fi

T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
cd "$T"

say "fetching sources"
git clone -q --depth 1 https://github.com/michaelforney/wld
git clone -q --depth 1 https://github.com/hmc-lib/hmc
git clone -q --depth 1 https://github.com/luwm-wm/luwm

say "building wld"
W="PREFIX=/usr ENABLE_INTEL=0 ENABLE_NOUVEAU=0"
(cd wld && make $W && $S make $W install) >/dev/null 2>&1 || die "wld failed"

say "building hmc"
H="PREFIX=/usr ENABLE_XWAYLAND=0"
(cd hmc && make $H && $S make $H install) >/dev/null 2>&1 || die "hmc failed"

say "building luwm"
L=lua5.4
for l in lua5.4 lua54 lua; do pkg-config --exists $l && { L=$l; break; }; done
(cd luwm && make LUA=$L && $S make LUA=$L install) >/dev/null || die "luwm failed"
(cd luwm && cc -Os -o png tools/png.c -lz &&
	$S install -m755 png tools/startw tools/setwall tools/snap /usr/bin) || die "tools failed"

say "done, run startw from a tty"
