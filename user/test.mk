CC = gcc
CFLAGS = -O2 -Wall -Werror -ffreestanding -fno-pie -fno-stack-protector \
		-fcf-protection=none -fno-asynchronous-unwind-tables \
		-fno-tree-loop-distribute-patterns -I$(USER_DIR)/libc/include -I$(USER_DIR)/testing
LDFLAGS = -static -nostdlib -no-pie -s -Wl,--build-id=none \
		-Wl,-z,noexecstack -Wl,-z,noseparate-code

LIBC = $(wildcard $(USER_DIR)/libc/*.c $(USER_DIR)/libc/*.S)
TESTING = $(wildcard $(USER_DIR)/testing/*.S)
HEADERS = $(wildcard $(USER_DIR)/libc/include/*.h \
					$(USER_DIR)/libc/include/sys/*.h $(USER_DIR)/testing/*.h)

all: sbin/init

sbin/init: $(wildcard src/*.c) $(LIBC) $(TESTING) $(HEADERS)
	mkdir -p sbin
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(wildcard src/*.c) $(LIBC) $(TESTING)

clean:
	rm -f sbin/init

.PHONY: all clean