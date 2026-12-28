CC     ?= cc
PKGS   := libavformat libavcodec libavutil libswscale libswresample sdl2
UI_PKGS := gtk4
CFLAGS += -O2 -g -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -pthread $(shell pkg-config --cflags $(PKGS))
UI_CFLAGS := $(shell pkg-config --cflags $(UI_PKGS))
UI_LIBS := $(shell pkg-config --libs $(UI_PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS)) -lm -pthread -ldl

multimedia := $(patsubst src/%.c,build/%.o,$(wildcard src/multimedia/*.c))
codifica := $(patsubst src/%.c,build/%.o,$(wildcard src/codifica/*.c))
modelo := $(patsubst src/%.c,build/%.o,$(wildcard src/modelo/*.c))
motor := $(patsubst src/%.c,build/%.o,$(wildcard src/motor/*.c))
interfaz := $(patsubst src/%.c,build/%.o,$(wildcard src/interfaz/*.c))

.PHONY: all clean

all: wok

wok: $(interfaz) $(motor) $(multimedia) $(modelo) $(codifica)
	$(CC) $(CFLAGS) $(UI_CFLAGS) -Isrc -o $@ $^ $(LDLIBS) $(UI_LIBS)

build/multimedia/%.o: src/multimedia/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Isrc -c -o $@ $<

build/codifica/%.o: src/codifica/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Isrc -c -o $@ $<

build/modelo/%.o: src/modelo/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Isrc -c -o $@ $<

build/motor/%.o: src/motor/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Isrc -c -o $@ $<

build/interfaz/%.o: src/interfaz/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(UI_CFLAGS) -Isrc -c -o $@ $<

-include $(wildcard build/*/*.d)

clean:
	rm -rf build wok
