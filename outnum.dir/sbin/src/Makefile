USER_DIR = ../../../user
CC = gcc
CFLAGS = -O2 -Wall -Werror -ffreestanding -fno-pie -fno-stack-protector \
         -fcf-protection=none -fno-asynchronous-unwind-tables \
         -fno-tree-loop-distribute-patterns -I$(USER_DIR)/libc/include
LDFLAGS = -static -nostdlib -no-pie -Wl,--build-id=none \
          -Wl,-z,noexecstack -Wl,-z,noseparate-code

LIBC = $(wildcard $(USER_DIR)/libc/*.c $(USER_DIR)/libc/*.S)

../init: init.c $(LIBC) Makefile
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ init.c $(LIBC)

.PHONY: clean
clean:
	rm -f ../init
