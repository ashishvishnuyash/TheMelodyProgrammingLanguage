CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -fwrapv -Wno-unused-parameter
INCLUDES = -Isrc/core -Isrc/frontend -Isrc/runtime -Isrc/stdlib -Isrc/pm -Isrc/test_runner -Isrc/formatter -Isrc/compiler
LDFLAGS = -lm -lpthread
ifeq ($(OS),Windows_NT)
    LDFLAGS += -lws2_32 -luser32 -lgdi32 -lole32
else
    LDFLAGS += -ldl
    CFLAGS += -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L
endif

BUILDDIR = build
OBJDIR = $(BUILDDIR)/obj

SRCS = src/core/value.c src/core/env.c src/core/heap.c src/compiler/native.c \
       src/frontend/lexer.c src/frontend/parser.c \
       src/runtime/interpreter.c src/runtime/repl.c \
       src/stdlib/net.c src/stdlib/os_module.c \
       src/stdlib/time_module.c src/stdlib/path_module.c \
       src/stdlib/http_module.c \
       src/stdlib/sqlite3.c src/stdlib/sqlite_module.c \
       src/stdlib/cli_module.c \
       src/stdlib/regex_engine.c src/stdlib/regex_module.c \
       src/stdlib/crypto_module.c src/stdlib/uuid_module.c \
       src/stdlib/url_module.c src/stdlib/log_module.c \
       src/stdlib/env_module.c src/stdlib/ui_module.c \
       src/test_runner/test_runner.c \
       src/formatter/formatter.c \
       src/pm/pm.c \
       src/main.c

OBJS = $(OBJDIR)/app.o $(OBJDIR)/plugin.o $(OBJDIR)/transport.o $(OBJDIR)/heap.o $(OBJDIR)/value.o $(OBJDIR)/env.o $(OBJDIR)/native.o \
       $(OBJDIR)/lexer.o $(OBJDIR)/parser.o \
       $(OBJDIR)/interpreter.o $(OBJDIR)/repl.o \
       $(OBJDIR)/net.o $(OBJDIR)/os_module.o \
       $(OBJDIR)/time_module.o $(OBJDIR)/path_module.o \
       $(OBJDIR)/http_module.o \
       $(OBJDIR)/sqlite3.o $(OBJDIR)/sqlite_module.o \
       $(OBJDIR)/cli_module.o \
       $(OBJDIR)/regex_engine.o $(OBJDIR)/regex_module.o \
       $(OBJDIR)/crypto_module.o $(OBJDIR)/uuid_module.o \
       $(OBJDIR)/url_module.o $(OBJDIR)/log_module.o \
       $(OBJDIR)/env_module.o $(OBJDIR)/ui_module.o \
       $(OBJDIR)/test_runner.o \
       $(OBJDIR)/formatter.o \
       $(OBJDIR)/pm.o \
       $(OBJDIR)/main.o

ifeq ($(OS),Windows_NT)
    TARGET = $(BUILDDIR)/melody.exe
    RM = del /Q 2>NUL
    RMDIR = rmdir /S /Q 2>NUL
    MKDIR = if not exist $(subst /,\,$1) mkdir $(subst /,\,$1)
else
    TARGET = $(BUILDDIR)/melody
    RM = rm -f
    RMDIR = rm -rf
    MKDIR = mkdir -p $1
endif

all: $(TARGET)

$(TARGET): $(OBJS) | $(BUILDDIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# Core
$(OBJDIR)/app.o: src/compiler/app.c src/runtime/interpreter.h src/frontend/parser.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<
$(OBJDIR)/plugin.o: src/core/plugin.c src/core/melody_plugin.h src/core/value.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<
$(OBJDIR)/heap.o: src/core/heap.c src/core/value.h src/core/env.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/value.o: src/core/value.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/env.o: src/core/env.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Frontend
$(OBJDIR)/native.o: src/compiler/native.c src/compiler/check.inc src/compiler/native.h src/frontend/parser.h src/frontend/lexer.h src/core/env.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/lexer.o: src/frontend/lexer.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/parser.o: src/frontend/parser.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Runtime
$(OBJDIR)/interpreter.o: src/runtime/interpreter.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/repl.o: src/runtime/repl.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Standard Library
ifeq ($(GTK),1)
    CFLAGS += -DMELODY_GTK $(shell pkg-config --cflags gtk+-3.0)
    LDFLAGS += $(shell pkg-config --libs gtk+-3.0)
endif
ifeq ($(CURL),1)
    CFLAGS += -DMELODY_CURL
    LDFLAGS += -lcurl -lpthread
endif
$(OBJDIR)/transport.o: src/stdlib/transport.c src/stdlib/websocket.inc src/stdlib/http_module.h src/core/value.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/net.o: src/stdlib/net.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/os_module.o: src/stdlib/os_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/time_module.o: src/stdlib/time_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/path_module.o: src/stdlib/path_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/http_module.o: src/stdlib/http_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/sqlite3.o: src/stdlib/sqlite3.c | $(OBJDIR)
	$(CC) -std=c11 -O2 -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -c -o $@ $<

$(OBJDIR)/sqlite_module.o: src/stdlib/sqlite_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/cli_module.o: src/stdlib/cli_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# New stdlib modules
$(OBJDIR)/regex_engine.o: src/stdlib/regex_engine.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/regex_module.o: src/stdlib/regex_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/crypto_module.o: src/stdlib/crypto_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/uuid_module.o: src/stdlib/uuid_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/url_module.o: src/stdlib/url_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/log_module.o: src/stdlib/log_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/env_module.o: src/stdlib/env_module.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(OBJDIR)/ui_module.o: src/stdlib/ui_module.c src/stdlib/ui_win32.inc src/stdlib/ui_gtk.inc src/stdlib/ui_module.h src/core/value.h | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Test runner
$(OBJDIR)/test_runner.o: src/test_runner/test_runner.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Formatter
$(OBJDIR)/formatter.o: src/formatter/formatter.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Package manager
$(OBJDIR)/pm.o: src/pm/pm.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

# Entry point
$(OBJDIR)/main.o: src/main.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c -o $@ $<

$(BUILDDIR):
	$(call MKDIR,$(BUILDDIR))

$(OBJDIR):
	$(call MKDIR,$(OBJDIR))

# Header dependencies
$(OBJDIR)/value.o: src/core/value.h src/core/env.h
$(OBJDIR)/env.o: src/core/env.h src/core/value.h
$(OBJDIR)/lexer.o: src/frontend/lexer.h src/core/value.h
$(OBJDIR)/parser.o: src/frontend/declarations.inc src/frontend/parser.h src/frontend/lexer.h src/core/value.h
$(OBJDIR)/interpreter.o: src/runtime/debug.inc src/runtime/tasks.inc src/runtime/interpreter.h src/frontend/parser.h src/core/env.h src/core/value.h src/stdlib/ui_module.h
$(OBJDIR)/repl.o: src/runtime/repl.h src/runtime/interpreter.h
$(OBJDIR)/net.o: src/stdlib/net.h src/core/value.h
$(OBJDIR)/os_module.o: src/stdlib/os_module.h src/core/value.h
$(OBJDIR)/time_module.o: src/stdlib/time_module.h src/core/value.h
$(OBJDIR)/path_module.o: src/stdlib/path_module.h src/core/value.h
$(OBJDIR)/http_module.o: src/stdlib/http_module.h src/core/value.h
$(OBJDIR)/sqlite_module.o: src/stdlib/sqlite_module.h src/stdlib/sqlite3.h src/core/value.h
$(OBJDIR)/cli_module.o: src/stdlib/cli_module.h src/core/value.h
$(OBJDIR)/regex_engine.o: src/stdlib/regex_engine.h
$(OBJDIR)/regex_module.o: src/stdlib/regex_module.h src/stdlib/regex_engine.h src/core/value.h
$(OBJDIR)/crypto_module.o: src/stdlib/crypto_module.h src/core/value.h
$(OBJDIR)/uuid_module.o: src/stdlib/uuid_module.h src/core/value.h
$(OBJDIR)/url_module.o: src/stdlib/url_module.h src/core/value.h
$(OBJDIR)/log_module.o: src/stdlib/log_module.h src/core/value.h
$(OBJDIR)/env_module.o: src/stdlib/env_module.h src/core/value.h
$(OBJDIR)/test_runner.o: src/test_runner/test_runner.h src/runtime/interpreter.h src/core/value.h
$(OBJDIR)/formatter.o: src/formatter/formatter.h src/frontend/lexer.h
$(OBJDIR)/pm.o: src/pm/pm.h
$(OBJDIR)/main.o: src/runtime/interpreter.h src/runtime/repl.h src/pm/pm.h src/test_runner/test_runner.h src/formatter/formatter.h src/compiler/native.h

clean:
	$(RMDIR) $(BUILDDIR)

debug: CFLAGS += -g -O0 -DDEBUG
debug: clean all

.PHONY: all clean debug
