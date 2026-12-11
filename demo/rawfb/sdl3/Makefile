CFLAGS += -std=c89 -Wall -Wextra -pedantic -Wno-unused-function -O0 -g
CFLAGS += `pkg-config sdl3 --cflags`
LIBS += `pkg-config sdl3 --libs` -lm

.PHONY: clean

demo: main.c ../nuklear_rawfb.h
	$(CC) -o demo main.c $(CFLAGS) $(LIBS)

clean:
	$(RM) demo
