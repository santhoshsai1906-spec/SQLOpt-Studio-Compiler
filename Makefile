CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Icompiler
SOURCES = compiler/main.c compiler/lexer.c compiler/parser.c compiler/catalog.c compiler/semantic.c compiler/logical_plan.c compiler/optimizer.c

.PHONY: all clean
all: sqlopt

sqlopt: $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $@

clean:
	rm -f sqlopt sqlopt.exe
