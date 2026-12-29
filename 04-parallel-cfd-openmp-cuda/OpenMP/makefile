CC = gcc
CFLAGS = -O3 -fopenmp
LDFLAGS = -lm 

all: solver

solver: main.c
	$(CC) $(CFLAGS) main.c -o solver $(LDFLAGS)

clean:
	rm -f solver results*.txt density*.png

clear: clean
