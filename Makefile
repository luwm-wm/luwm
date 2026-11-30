# hmc source tree
HMC = ../hmc
PKG_CONFIG = pkg-config
CFLAGS = -std=c11 -Os -Wall
PREFIX = /usr

luwm: luwm.c
	$(CC) $(CFLAGS) -I$(HMC)/libhmc -s -o luwm luwm.c `$(PKG_CONFIG) --cflags --libs hmc pixman-1 wld` -lm

install: luwm
	install -Dm755 luwm $(DESTDIR)$(PREFIX)/bin/luwm

clean:
	rm -f luwm
