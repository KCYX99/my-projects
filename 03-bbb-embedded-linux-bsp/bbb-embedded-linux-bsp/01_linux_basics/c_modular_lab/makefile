CC := gcc
CFLAGS := -Wall
LDFLAGS := -lm
SRCS := main.c circle.c triangle.c
TARGET := run

all: $(TARGET)

$(TARGET): $(SRCS) circle.h triangle.h
	$(CC) $(CFLAGS) $(SRCS) $(LDFLAGS) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean
