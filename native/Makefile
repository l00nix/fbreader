IA16_CC ?= ia16-elf-gcc
ELKS_FLAGS = -march=i8086 -mtune=i8086 -mcmodel=small -melks-libc \
             -Os -Wall -Wextra -Werror -maout-heap=1024 -maout-stack=2048

fbreader: fbreader.c
	$(IA16_CC) $(ELKS_FLAGS) $< -o $@

.PHONY: clean
clean:
	$(RM) fbreader
