mts: mts.c
	gcc -o mts -pthread mts.c
clean:
	rm -f mts
