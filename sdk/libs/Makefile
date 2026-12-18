# PC unit tests of the open source SDK libraries (native gcc): make -C sdk/libs test
CC = gcc
CFLAGS := -std=c99 -O2 -Wall -Wextra -Wno-unused-function
LIBS := -lm
TESTS := pocsag misc scan ax25 map
.PHONY: test clean
test: $(addprefix _pc/test_,$(TESTS))
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done
_pc:
	mkdir -p _pc
_pc/test_pocsag: tests/test_pocsag.c cecpocsag.c cecpocsag.h | _pc
	$(CC) $(CFLAGS) -o $@ tests/test_pocsag.c cecpocsag.c $(LIBS)
_pc/test_misc: tests/test_misc.c ceccrc.h cecgeo.h cecdsp.h | _pc
	$(CC) $(CFLAGS) -o $@ tests/test_misc.c $(LIBS)
_pc/test_scan: tests/test_scan.c cecscan.c cecscan.h | _pc
	$(CC) $(CFLAGS) -o $@ tests/test_scan.c cecscan.c
_pc/test_ax25: tests/test_ax25.c cecax25.c cecax25.h ceccrc.h | _pc
	$(CC) $(CFLAGS) -o $@ tests/test_ax25.c cecax25.c $(LIBS)
_pc/test_map: tests/test_map.c cecmap.c cecmap.h | _pc
	$(CC) $(CFLAGS) -o $@ tests/test_map.c cecmap.c
clean:
	rm -rf _pc
