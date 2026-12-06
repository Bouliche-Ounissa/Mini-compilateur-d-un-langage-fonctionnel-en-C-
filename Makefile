# Makefile : "make" compile, "make run" exécute sur l'exemple, "make clean" nettoie
CC     = gcc
CFLAGS = -std=c99 -Wall -Wextra -g
SRC    = $(wildcard src/*.c)

minicomp: $(SRC) $(wildcard src/*.h)
	$(CC) $(CFLAGS) -o minicomp $(SRC)

run: minicomp
	./minicomp tests/exemple.mf intermediate_code.txt

clean:
	rm -f minicomp intermediate_code.txt
