CC = gcc
CFLAGS = -Wall -Wextra -g -Iinclude
LDLIBS = -lz -lcrypto

SRC = $(wildcard src/*.c)

tiny-git: $(SRC)
	$(CC) $(CFLAGS) -o tiny-git $(SRC) $(LDLIBS)

clean:
	rm -f tiny-git