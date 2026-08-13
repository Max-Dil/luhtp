CC ?= gcc
CFLAGS ?= -O3 -fPIC -Wall -Wextra -fomit-frame-pointer -march=native
INCLUDES ?= $(shell pkg-config --cflags luajit 2>/dev/null || echo "-I/usr/include/luajit-2.1 -I/usr/local/include/luajit-2.1")
LDFLAGS ?= -shared

TARGETS = ws_frame.so ws_tools.so
SRCS = ws_frame.c ws_tools.c

all: $(TARGETS)

ws_frame.so: ws_frame.c
	$(CC) $(CFLAGS) $(INCLUDES) $(LDFLAGS) -o $@ $^

ws_tools.so: ws_tools.c
	$(CC) $(CFLAGS) $(INCLUDES) $(LDFLAGS) -o $@ $^

clean:
	rm -f $(TARGETS) *.o

.PHONY: all clean