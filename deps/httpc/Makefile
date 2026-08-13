CC = gcc
CFLAGS = -O2 -Wall -fPIC
LDFLAGS = -shared
TARGET = httpc.so

SOURCES = httpc.c trace.c co.c
OBJECTS = $(SOURCES:.c=.o)

LOCAL_INC = .
LUA_INC = /usr/include/luajit-2.1
CURL_INC = /usr/include
UV_INC = /usr/include

CFLAGS += -I$(LOCAL_INC) -I$(LUA_INC) -I$(CURL_INC) -I$(UV_INC)

LIBS = -lcurl -lluajit-5.1 -luv -lm

all: $(TARGET)

$(TARGET): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)

rebuild: clean all

.PHONY: all clean rebuild