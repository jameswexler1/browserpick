# SPDX-License-Identifier: GPL-3.0-only
include config.mk
BIN = $(DESTDIR)$(PREFIX)/bin/browserpick

browserpick: browserpick.c config.h config.mk Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ browserpick.c $(LDLIBS)

install: browserpick
	install -Dm755 browserpick "$(BIN)"

uninstall:
	rm -f -- "$(BIN)"

clean:
	rm -f browserpick

.PHONY: install uninstall clean
