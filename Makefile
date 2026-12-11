CC = gcc
FLAGS = -Wall -Wextra

all: ship captain ursula

ship: ship.c map.c
	$(CC) $(FLAGS) ship.c map.c -o ship

captain: captain.c map.c
	$(CC) $(FLAGS) captain.c map.c -o captain

ursula: ursula.c map.c 
	$(CC) $(FLAGS) ursula.c map.c -o ursula

clean:
	rm -f ship captain ursula

