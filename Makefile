CFLAGS = -O3 -fno-math-errno -Wall -Wextra -std=gnu11
LDLIBS = -lX11 -lXext -lm
byte: byte.c fur.h renderer.h poses.h motion.h
	$(CC) $(CFLAGS) -o $@ byte.c $(LDLIBS)
# The rear view supplies a clean fur texture without baked-in facial features.
fur.h: assets/byte-turnaround.png
	convert $< -crop 400x330+914+119 +repage -resize 128x108! -depth 8 rgb:- | xxd -i > $@
test: byte
	$(CC) $(CFLAGS) -o test_motion test_motion.c -lm
	./test_motion
	node --test test.js
	python3 smoke.py
.PHONY: test
