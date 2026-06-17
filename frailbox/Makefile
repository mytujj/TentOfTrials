CC = gcc
UNAME := $(shell uname -s)
CFLAGS = -Wall -Werror -Wextra -std=gnu2x -O2 -g
CFLAGS += -D_FORTIFY_SOURCE=3
CFLAGS += -fstack-protector-strong
CFLAGS += -fPIE
ifdef USE_BUDDY_ALLOCATOR
CFLAGS += -DUSE_BUDDY_ALLOCATOR
endif
ifeq ($(UNAME),Linux)
LDFLAGS = -pie -z relro -z now
else
LDFLAGS =
endif

SRCDIR = src
INCDIR = include
BUILDDIR = build

SRCS = $(wildcard $(SRCDIR)/*.c) main.c
OBJS = $(patsubst %.c, $(BUILDDIR)/%.o, $(SRCS))
DEPS = $(OBJS:.o=.d)

TARGET = frailbox

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -I$(INCDIR) $^ -o $@ $(LDFLAGS)

$(BUILDDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(INCDIR) -MMD -MP -c $< -o $@

-include $(DEPS)

clean:
	rm -rf $(BUILDDIR) $(TARGET) test_buddy

distclean: clean
	rm -rf *.o *.d

test: $(TARGET)
	./$(TARGET) --sandbox-type seccomp --memory-limit 64 --verbose

test-buddy: build/tests/test_buddy.o build/src/buddy.o
	$(CC) $(CFLAGS) -I$(INCDIR) $^ -o test_buddy
	./test_buddy

valgrind: $(TARGET)
	valgrind --leak-check=full --show-leak-kinds=all ./$(TARGET)

.PHONY: all clean distclean test test-buddy valgrind
