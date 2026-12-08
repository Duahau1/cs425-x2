CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -O2
LDLIBS ?= -lssl -lcrypto

# On a Mac the system OpenSSL is LibreSSL; use Homebrew's openssl@3 if present.
BREW_SSL := $(shell brew --prefix openssl@3 2>/dev/null)
ifneq ($(BREW_SSL),)
CPPFLAGS += -I$(BREW_SSL)/include
LDFLAGS  += -L$(BREW_SSL)/lib
endif

.PHONY: all clean

all: tlscheck

tlscheck: tlscheck.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f tlscheck
