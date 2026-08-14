CC = gcc
CFLAGS = -O3 -fPIC -std=c11 -Wall -Wextra -pthread -D_GNU_SOURCE
LDFLAGS = -shared -pthread

TARGET = postgres.so

SRCS = co.c \
       lunet_db_postgres.c \
       lunet_mem.c \
       postgres.c \
       trace.c

OBJS = $(SRCS:.c=.o)

INCLUDES = -I.

LUAJIT_CFLAGS ?= $(shell pkg-config --cflags luajit 2>/dev/null || echo "-I/usr/include/luajit-2.1")
LIBUV_CFLAGS  ?= $(shell pkg-config --cflags libuv 2>/dev/null)
POSTGRES_CFLAGS ?= $(shell pkg-config --cflags libpq 2>/dev/null || echo "-I/usr/include/postgresql")
ZLIB_CFLAGS   ?= $(shell pkg-config --cflags zlib 2>/dev/null)

DEFINES = -DLUNET_HAS_DB -DLUNET_DB_POSTGRES

LIBUV_LIBS  ?= $(shell pkg-config --libs libuv 2>/dev/null || echo "-luv")
POSTGRES_LIBS ?= $(shell pkg-config --libs libpq 2>/dev/null || echo "-lpq")
ZLIB_LIBS   ?= $(shell pkg-config --libs zlib 2>/dev/null || echo "-lz")
SYS_LIBS     = -lpthread -ldl -lm

ALL_CFLAGS  = $(CFLAGS) $(DEFINES) $(INCLUDES) $(LUAJIT_CFLAGS) $(LIBUV_CFLAGS) $(POSTGRES_CFLAGS) $(ZLIB_CFLAGS)
ALL_LDFLAGS = $(LDFLAGS) $(POSTGRES_LIBS) $(LIBUV_LIBS) $(ZLIB_LIBS) $(SYS_LIBS)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(ALL_LDFLAGS) -o $@

%.o: %.c
	$(CC) $(ALL_CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)