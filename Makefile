CFLAGS = -O3 -fno-math-errno -Wall -Wextra -std=gnu11
LDLIBS = -lX11 -lXext -lm
byte: byte.c fur.h renderer.h poses.h work.h motion.h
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

.PHONY: export
export: build/export
	python3 tools/export.py
	python3 tools/package.py
build/fur-hd.h: assets/byte-turnaround.png
	mkdir -p build
	convert $< -crop 400x330+914+119 +repage -resize 384x324! -depth 8 rgb:- | xxd -i > $@
build/export: tools/export.c build/fur-hd.h renderer.h poses.h work.h motion.h
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ tools/export.c -lm
