CC = gcc
CFLAGS = -O3 -fPIC -std=c11 -Wall -Wextra -pthread -D_GNU_SOURCE
LDFLAGS = -shared -pthread

TARGET_REDIS = redis.so

# Общие файлы движка, которые нужны всем модулям
CORE_SRCS = co.c lunet_mem.c trace.c
CORE_OBJS = $(CORE_SRCS:.c=.o)

REDIS_SRCS = lunet_redis.c
REDIS_OBJS = $(REDIS_SRCS:.c=.o)

INCLUDES = -I.

LUAJIT_CFLAGS ?= $(shell pkg-config --cflags luajit 2>/dev/null || echo "-I/usr/include/luajit-2.1")
LIBUV_CFLAGS  ?= $(shell pkg-config --cflags libuv 2>/dev/null)
SQLITE3_CFLAGS ?= $(shell pkg-config --cflags sqlite3 2>/dev/null || echo "")
HIREDIS_CFLAGS ?= $(shell pkg-config --cflags hiredis 2>/dev/null || echo "")
ZLIB_CFLAGS   ?= $(shell pkg-config --cflags zlib 2>/dev/null)

DEFINES = -DLUNET_HAS_DB -DLUNET_DB_SQLITE3 -DLUNET_HAS_REDIS

LIBUV_LIBS  ?= $(shell pkg-config --libs libuv 2>/dev/null || echo "-luv")
HIREDIS_LIBS ?= $(shell pkg-config --libs hiredis 2>/dev/null || echo "-lhiredis")
ZLIB_LIBS   ?= $(shell pkg-config --libs zlib 2>/dev/null || echo "-lz")
SYS_LIBS     = -lpthread -ldl -lm

ALL_CFLAGS  = $(CFLAGS) $(DEFINES) $(INCLUDES) $(LUAJIT_CFLAGS) $(LIBUV_CFLAGS) $(SQLITE3_CFLAGS) $(HIREDIS_CFLAGS) $(ZLIB_CFLAGS)

.PHONY: all clean

all: $(TARGET_REDIS)

$(TARGET_REDIS): $(CORE_OBJS) $(REDIS_OBJS)
	$(CC) $(CORE_OBJS) $(REDIS_OBJS) $(LDFLAGS) $(HIREDIS_LIBS) $(LIBUV_LIBS) $(SYS_LIBS) -o $@

%.o: %.c
	$(CC) $(ALL_CFLAGS) -c $< -o $@

clean:
	rm -f $(CORE_OBJS) $(SQLITE_OBJS) $(REDIS_OBJS) $(TARGET_REDIS)