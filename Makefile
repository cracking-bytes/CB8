CFLAGS = -Os -Wall -Wextra -std=gnu11
byte: byte.c pixels.h walk.h poses.h
	$(CC) $(CFLAGS) -o $@ byte.c -lX11 -lXext -lm
pixels.h: assets/byte-full-96.png
	convert $< -depth 8 rgba:- | xxd -i > $@
test: byte
	node --test test.js
	python3 smoke.py
.PHONY: test
