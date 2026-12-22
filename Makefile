VERSION = 0.2

# paths
PREFIX   ?= /usr/local
BINDIR   ?= $(PREFIX)/bin
MANDIR   ?= $(PREFIX)/share/man/man1

# tooling
CC       ?= cc
SCANNER   = wayland-scanner
PKGCONF   = pkg-config

# flags
PKGS      = wayland-client cairo pangocairo gio-2.0 gio-unix-2.0 \
            gdk-pixbuf-2.0 json-glib-1.0
CFLAGS   := -std=c99 -O2 -march=native -Wall -Wextra -Wpedantic -Wno-format-truncation \
            $(shell $(PKGCONF) --cflags $(PKGS)) \
            -I. -Isrc -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE
LDFLAGS  :=
LDLIBS   := $(shell $(PKGCONF) --libs $(PKGS)) -lm

# protocol
WLR_XML   = protocols/wlr-layer-shell-unstable-v1.xml
FOREIGN_XML = protocols/wlr-foreign-toplevel-management-unstable-v1.xml
XDG_XML   = $(shell $(PKGCONF) --variable=pkgdatadir wayland-protocols)/stable/xdg-shell/xdg-shell.xml
BUILD     = build

# source lists
PROTOSRC  = build/wlr-layer-shell-protocol.c
FOREIGN_SRC = build/wlr-foreign-toplevel-management-protocol.c
FOREIGN_HDR = build/wlr-foreign-toplevel-management-client-protocol.h
PROTO_OBJS= build/wlr-layer-shell-protocol.o build/xdg-shell-protocol.o \
            build/wlr-foreign-toplevel-management-protocol.o
CORE_SRCS = src/hud.c src/theme.c src/draw.c src/icons.c src/data.c \
            src/overview.c src/hub.c src/toplevel.c
CORE_OBJS = $(CORE_SRCS:.c=.o) $(PROTO_OBJS)

MAIN      = jthub
CTL       = jthubctl
TESTDRAW  = build/testdraw
CORE_HDRS = src/core.h src/hud.h src/theme.h src/draw.h src/icons.h \
            src/data.h src/overview.h src/hub.h

all: config.h $(BUILD)/wlr-layer-shell-client-protocol.h $(FOREIGN_HDR) \
     $(MAIN) $(CTL)

# dwl-style: first build copies config.def.h -> config.h if absent
config.h: config.def.h
	cp $< $@

# wayland protocol codegen
$(BUILD)/wlr-layer-shell-client-protocol.h: $(WLR_XML) | $(BUILD)
	$(SCANNER) client-header < $< > $@

$(BUILD)/wlr-layer-shell-protocol.c: $(WLR_XML) | $(BUILD)
	$(SCANNER) private-code < $< > $@

$(BUILD)/wlr-layer-shell-protocol.o: $(BUILD)/wlr-layer-shell-protocol.c $(BUILD)/wlr-layer-shell-client-protocol.h
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/xdg-shell-protocol.c: | $(BUILD)
	$(SCANNER) private-code < $(XDG_XML) > $@

$(BUILD)/xdg-shell-protocol.o: $(BUILD)/xdg-shell-protocol.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(FOREIGN_HDR): $(FOREIGN_XML) | $(BUILD)
	$(SCANNER) client-header < $< > $@

$(FOREIGN_SRC): $(FOREIGN_XML) | $(BUILD)
	$(SCANNER) private-code < $< > $@

$(BUILD)/wlr-foreign-toplevel-management-protocol.o: $(FOREIGN_SRC) $(FOREIGN_HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

# ---------- targets ----------
$(MAIN): src/main.o $(CORE_OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(CTL): jthubctl.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

# headless render test (no compositor needed)
$(TESTDRAW): test_draw.c $(CORE_OBJS) config.h $(CORE_HDRS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ test_draw.c $(CORE_OBJS) $(LDLIBS)

testdraw: $(TESTDRAW)
	./$(TESTDRAW)

# ---------- dependency rules ----------
# (config.def.h is copied into config.h, and the header deps below keep
# object files honest when the public structs change.)
src/toplevel.o: $(FOREIGN_HDR)
src/%.o: src/%.c config.h $(CORE_HDRS)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(CORE_OBJS) src/main.o $(MAIN) $(CTL) $(TESTDRAW)

distclean: clean
	rm -rf $(BUILD) config.h

install: all
	mkdir -p $(DESTDIR)$(BINDIR)
	install -m755 $(MAIN) $(DESTDIR)$(BINDIR)/$(MAIN)
	install -m755 $(CTL) $(DESTDIR)$(BINDIR)/$(CTL)
	mkdir -p $(DESTDIR)$(MANDIR)
	install -m644 $(MAIN).1 $(DESTDIR)$(MANDIR)/$(MAIN).1

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(MAIN)
	rm -f $(DESTDIR)$(BINDIR)/$(CTL)
	rm -f $(DESTDIR)$(MANDIR)/$(MAIN).1

.PHONY: all clean distclean install uninstall testdraw
