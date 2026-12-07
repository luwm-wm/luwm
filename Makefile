# hmc source tree
HMC = ../hmc
PKG_CONFIG = pkg-config
CFLAGS = -std=c11 -Os -Wall
PREFIX = /usr
# lua 5.4; the pkg-config name differs between systems (lua5.4, lua54, lua)
LUA = lua5.4

luwm: luwm.c
	$(CC) $(CFLAGS) -I$(HMC)/libhmc -DSHARE=\"$(PREFIX)/share/luwm\" -s -o luwm luwm.c \
		`$(PKG_CONFIG) --cflags --libs hmc pixman-1 wld xkbcommon $(LUA)` -lm

install: luwm
	install -Dm755 luwm $(DESTDIR)$(PREFIX)/bin/luwm
	install -Dm644 config.lua $(DESTDIR)$(PREFIX)/share/luwm/config.lua

clean:
	rm -f luwm
