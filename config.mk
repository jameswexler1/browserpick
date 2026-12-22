# SPDX-License-Identifier: GPL-3.0-only
PREFIX ?= $(HOME)/.local
PKGS = x11 xrender xinerama xext cairo-xlib pangocairo
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS)) -lm
