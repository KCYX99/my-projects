CC = nvcc
ARCH ?= sm_120
CFLAGS = -O3 -arch=compute_$(subst sm_,,$(ARCH)) -code=$(ARCH)

all: solver

solver: main.cu
	$(CC) $(CFLAGS) main.cu -o solver

clean:
	rm -f solver results*.txt density*.png

clear: clean
