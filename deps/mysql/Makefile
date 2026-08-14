CC = gcc
CFLAGS = -O3 -fPIC -std=c11 -Wall -Wextra -pthread -D_GNU_SOURCE
LDFLAGS = -shared -pthread

TARGET = mysql.so

SRCS = co.c \
       lunet_db_mysql.c \
       lunet_mem.c \
       mysql.c \
       trace.c

OBJS = $(SRCS:.c=.o)

INCLUDES = -I.

LUAJIT_CFLAGS ?= $(shell pkg-config --cflags luajit 2>/dev/null || echo "-I/usr/include/luajit-2.1")
LIBUV_CFLAGS  ?= $(shell pkg-config --cflags libuv 2>/dev/null)
MYSQL_CFLAGS  ?= $(shell pkg-config --cflags mariadb 2>/dev/null || pkg-config --cflags mysqlclient 2>/dev/null || mysql_config --cflags 2>/dev/null)
ZLIB_CFLAGS   ?= $(shell pkg-config --cflags zlib 2>/dev/null)

DEFINES = -DLUNET_HAS_DB -DLUNET_DB_MYSQL

LIBUV_LIBS  ?= $(shell pkg-config --libs libuv 2>/dev/null || echo "-luv")
MYSQL_LIBS  ?= $(shell pkg-config --libs mariadb 2>/dev/null || pkg-config --libs mysqlclient 2>/dev/null || mysql_config --libs 2>/dev/null || echo "-lmysqlclient")
ZLIB_LIBS   ?= $(shell pkg-config --libs zlib 2>/dev/null || echo "-lz")
SYS_LIBS     = -lpthread -ldl -lm

ALL_CFLAGS  = $(CFLAGS) $(DEFINES) $(INCLUDES) $(LUAJIT_CFLAGS) $(LIBUV_CFLAGS) $(MYSQL_CFLAGS) $(ZLIB_CFLAGS)
ALL_LDFLAGS = $(LDFLAGS) $(MYSQL_LIBS) $(LIBUV_LIBS) $(ZLIB_LIBS) $(SYS_LIBS)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(ALL_LDFLAGS) -o $@

%.o: %.c
	$(CC) $(ALL_CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)