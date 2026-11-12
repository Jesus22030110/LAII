CC = cc
CFLAGS = -std=c11 -Wall -Wextra -Isrc
LDFLAGS = -lm

SRC = src/comun.c src/lexer.c src/parser.c src/simbolos.c src/intermedio.c \
      src/semantico.c src/codegen.c src/compilador.c

.PHONY: all check clean

all: canvasscript comprobar

canvasscript: $(SRC) src/main.c src/servidor.c
	$(CC) $(CFLAGS) -o $@ $(SRC) src/main.c src/servidor.c $(LDFLAGS)

comprobar: $(SRC) src/comprobar.c
	$(CC) $(CFLAGS) -o $@ $(SRC) src/comprobar.c $(LDFLAGS)

check: comprobar
	./comprobar

clean:
	rm -f comprobar
	@if [ -f canvasscript ]; then rm -f canvasscript; fi
