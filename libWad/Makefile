libWad.a: Wad.o
	ar rcs libWad.a Wad.o

Wad.o: Wad.cpp Wad.h
	g++ -Wall -g -c -std=c++17 Wad.cpp

clean:
	rm -f *.o *.a