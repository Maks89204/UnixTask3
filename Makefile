CC = gcc
CFLAGS = -Wall -g

all: myinit test1 test2 test3

myinit: myinit.c
	$(CC) $(CFLAGS) -o myinit myinit.c

test1: test1.c
	$(CC) $(CFLAGS) -o test1 test1.c

test2: test2.c
	$(CC) $(CFLAGS) -o test2 test2.c

test3: test3.c
	$(CC) $(CFLAGS) -o test3 test3.c

clean:
	rm -f myinit test1 test2 test3
.PHONY: all clean
EOF
