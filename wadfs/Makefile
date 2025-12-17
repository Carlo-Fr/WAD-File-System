wadfs: wadfs.cpp
	g++ -Wall -g -D_FILE_OFFSET_BITS=64 -DFUSE_USE_VERSION=26 -std=c++17 wadfs.cpp -o wadfs -L../libWad -lWad -lfuse

clean:
	rm -f wadfs