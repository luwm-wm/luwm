# hmc source tree
HMC = ../hmc
PKG_CONFIG = pkg-config
CFLAGS = -std=c11 -Os -Wall
PREFIX = /usr/local

luwm: luwm.c
	$(CC) $(CFLAGS) -I$(HMC)/libhmc -s -o luwm luwm.c -L$(HMC)/libhmc `$(PKG_CONFIG) --cflags --libs hmc` -lm

install: luwm
	install -Dm755 luwm $(DESTDIR)$(PREFIX)/bin/luwm

clean:
	rm -f luwm
