CC := gcc
INCDIR := include
SRCDIR := src
OBJDIR := objects
TARGET := pgmview

# without SDL2 the compiler just says SDL.h is missing, so say what to install instead (make clean still works)
ifneq ($(MAKECMDGOALS),clean)
ifeq ($(shell command -v sdl2-config 2> /dev/null),)
$(error SDL2 isnt installed. Mac: brew install sdl2, Linux: sudo apt install libsdl2-dev, Windows: see Building in the README)
endif
endif

# -O2 so the timings are for optimized code, -g still lets you debug (use -O0 instead if stepping jumps around)
CFLAGS := -std=c17 -Wall -Wextra -O2 -g $(shell sdl2-config --cflags)
LDFLAGS := -pthread
LDLIBS := $(shell sdl2-config --libs)

# on windows (msys2)  for some reason sdl2-config makes a window only program with no console, so some of the metrics dont print
# -mconsole gives the console back. gcc also puts .exe on the end of the name there
ifeq ($(OS),Windows_NT)
    TARGET := pgmview.exe
    LDLIBS += -mconsole
endif

SRCS := $(wildcard $(SRCDIR)/*.c)
OBJS := $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(SRCS))

# all and clean arent files, so make always runs them
.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $(TARGET) $(LDLIBS)

$(OBJDIR):
	mkdir -p $(OBJDIR)

# the headers are listed too, so changing a struct in a .h rebuilds every .c that uses it
$(OBJDIR)/%.o: $(SRCDIR)/%.c $(wildcard $(INCDIR)/*.h) | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@-rm -rf *.o $(OBJDIR) $(TARGET) test_files