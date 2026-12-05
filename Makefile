CC := gcc
INCDIR := include
SRCDIR := src
OBJDIR := objects
TARGET := pgmview

CFLAGS := -std=c17 -Wall -Wextra -g $(shell sdl2-config --cflags)
LDFLAGS := -pthread
LDLIBS := $(shell sdl2-config --libs)

SRCS := $(wildcard $(SRCDIR)/*.c)
OBJS := $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $(TARGET) $(LDLIBS)

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@-rm -rf *.o $(OBJDIR) $(TARGET)