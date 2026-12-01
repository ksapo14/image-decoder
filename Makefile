CC := gcc
CFLAGS := -std=c17 -Wall -Wextra -g -pthread $(shell sdl2-config --cflags)

SRCDIR := src
INCDIR := include
OBJDIR := objects
TARGET := imgout

SRCS := $(wildcard $(SRCDIR)/*.c)
OBJS := $(patsubst $(OBJDIR)/%.c,$(OBJDIR)/%.o, $(SRCS))


all: $(TARGET)

$(TARGET) : $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET)

$(OBJDIR):
	mkdir $(OBJDIR)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@-rm -rf *.o $(OBJDIR)
	@-rm -f imgout