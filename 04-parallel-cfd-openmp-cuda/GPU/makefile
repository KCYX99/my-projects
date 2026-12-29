CC = nvcc
CFLAGS = -arch=compute_120 -code=sm_120 
LDFLAGS = -O3

all: solver

solver: main.cu
	$(CC)  main.cu $(CFLAGS)-o solver $(LDFLAGS)

clean:
	rm -f solver results*.txt density*.png

clear: clean
