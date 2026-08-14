CC = gcc
CFLAGS = -O3 -fPIC -std=c11 -Wall -Wextra -pthread -D_GNU_SOURCE
LDFLAGS = -shared -pthread

TARGET = sqlite3.so

SRCS = co.c \
       lunet_mem.c \
       lunet_db_sqlite3.c \
       sqlite3.c \
       trace.c

OBJS = $(SRCS:.c=.o)

INCLUDES = -I.

LUAJIT_CFLAGS ?= $(shell pkg-config --cflags luajit 2>/dev/null || echo "-I/usr/include/luajit-2.1")
LIBUV_CFLAGS  ?= $(shell pkg-config --cflags libuv 2>/dev/null)
SQLITE3_CFLAGS ?= $(shell pkg-config --cflags sqlite3 2>/dev/null || echo "")
ZLIB_CFLAGS   ?= $(shell pkg-config --cflags zlib 2>/dev/null)

DEFINES = -DLUNET_HAS_DB -DLUNET_DB_SQLITE3

LIBUV_LIBS  ?= $(shell pkg-config --libs libuv 2>/dev/null || echo "-luv")
SQLITE3_LIBS ?= $(shell pkg-config --libs sqlite3 2>/dev/null || echo "-lsqlite3")
ZLIB_LIBS   ?= $(shell pkg-config --libs zlib 2>/dev/null || echo "-lz")
SYS_LIBS     = -lpthread -ldl -lm

ALL_CFLAGS  = $(CFLAGS) $(DEFINES) $(INCLUDES) $(LUAJIT_CFLAGS) $(LIBUV_CFLAGS) $(SQLITE3_CFLAGS) $(ZLIB_CFLAGS)
ALL_LDFLAGS = $(LDFLAGS) $(SQLITE3_LIBS) $(LIBUV_LIBS) $(ZLIB_LIBS) $(SYS_LIBS)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(ALL_LDFLAGS) -o $@

%.o: %.c
	$(CC) $(ALL_CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)