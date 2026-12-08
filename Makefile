CC = gcc
CFLAGS = -Wall -Wextra -pthread

all: virtualSwitch virtualPort

virtualSwitch: virtualSwitch.c
	$(CC) $(CFLAGS) virtualSwitch.c -o virtualSwitch

virtualPort: virtualPort.c tap_utils.c tap_utils.h sys_utils.h
	$(CC) $(CFLAGS) virtualPort.c tap_utils.c -o virtualPort

clean:
	rm -f virtualSwitch virtualPort

.PHONY: all clean
