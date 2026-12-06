CC      = gcc
CFLAGS  = -shared -fPIC -Wall -Wextra -fno-omit-frame-pointer -O2 -std=gnu11
SRC     = src/main.c src/sandbox.c

asgard.so: $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f asgard

.PHONY: clean
