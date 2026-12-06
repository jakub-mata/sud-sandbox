CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=gnu11
SRC     = src/main.c src/heimdall.c src/observer.c src/collector.c

heimdall: $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f heimdall

.PHONY: clean
