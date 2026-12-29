CC      ?= cc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra
CPPFLAGS += -D_GNU_SOURCE
PREFIX  ?= /usr/local


SOURCES := $(wildcard src/*.c)
HEADERS := $(wildcard src/*.h)

.PHONY: all test debug clean install

all: cshell

cshell: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SOURCES)

test: cshell
	./test.sh

debug: clean
	$(MAKE) CFLAGS="-g -std=c11 -Wall -Wextra -fsanitize=address,undefined"

clean:
	rm -f cshell

install: cshell
	install -Dm755 cshell $(DESTDIR)$(PREFIX)/bin/cshell
