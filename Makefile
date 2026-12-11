CC ?= cc

VARIANT ?= six
VARIANTS := six shako horde doublechess musketeer berolina falconhunter chess960 \
	reallybadchess kingofthehill threecheck all grasshopper chancellor \
	archbishop amazon nightrider camel zebra cannon \
	embassy gothic janus grand modern bear wildebeest wolf maharajah \
	seirawan atomic antichess crazyhouse duck andernach absorption \
	stratomic cheskers
VARIANT_UPPER := $(shell echo $(VARIANT) | tr 'a-z' 'A-Z')
VERSION := $(shell cat VERSION 2>/dev/null || echo 0.0.0-dev)
VERSION_DEFINE := -DENGINE_VERSION='"$(VERSION)"'

CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function
CFLAGS += -D_POSIX_C_SOURCE=200809L -pthread
CFLAGS += -DVARIANT_$(VARIANT_UPPER) $(VERSION_DEFINE)
CFLAGS += -Isrc -Ilibs/unity -Ivendor/cjson

ALL_SRC := $(wildcard src/*.c) src/variants/$(VARIANT)/variant.c

# Shared core: no entry point, no JSON/HTTP layer, no test harness.
CORE_SRC := $(filter-out src/main.c src/server_main.c src/engine_ops.c \
	src/httpserver.c src/server_config.c src/test.c src/uci.c,$(ALL_SRC))

UCI_SRC := $(CORE_SRC) src/uci.c src/main.c
SERVER_SRC := $(CORE_SRC) src/engine_ops.c src/httpserver.c src/server_config.c \
	src/server_main.c vendor/cjson/cJSON.c
TEST_SRC := $(CORE_SRC) src/engine_ops.c vendor/cjson/cJSON.c \
	src/test.c libs/unity/unity.c

UCI_BIN := bin/engine-$(VARIANT)
SERVER_BIN := bin/engine-$(VARIANT)-server
TEST_BIN := bin/test-$(VARIANT)

# Measurement tools in tools/. Each one links the core of the selected variant.
TOOLS := perftsuite raybench magicgen match pieceval treedump texelfeat texelfit branching
TOOL_BINS := $(foreach t,$(TOOLS),bin/$(t)-$(VARIANT))

WASM_DIR := dist/wasm
WASM_SRC := $(CORE_SRC) src/engine_ops.c vendor/cjson/cJSON.c src/wasm/bindings.c

.PHONY: all build server test all-tests tools wasm wasm-all release clean distclean

all:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory build VARIANT=$$v || exit 1; \
	done

build: $(UCI_BIN) $(SERVER_BIN)

server: $(SERVER_BIN)

$(UCI_BIN): $(UCI_SRC) VERSION
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(UCI_SRC) $(LDFLAGS)

$(SERVER_BIN): $(SERVER_SRC) VERSION
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(SERVER_SRC) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRC) VERSION
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) $(LDFLAGS)

all-tests:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory test VARIANT=$$v || exit 1; \
	done

tools: $(TOOL_BINS)

# treedump needs the search trace hook.
bin/treedump-$(VARIANT): CFLAGS += -DSEARCH_TRACE

bin/%-$(VARIANT): tools/%.c $(CORE_SRC) VERSION
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $< $(CORE_SRC) $(LDFLAGS) -lm

# Builds one ES-module WASM artifact per variant. Requires Docker (the Emscripten
# image is pulled on first use). Output is dist/wasm/engine-<variant>.js, a
# SINGLE_FILE build, so the .wasm payload is embedded in the JS module.
wasm:
	@mkdir -p $(WASM_DIR)
	MSYS_NO_PATHCONV=1 docker run --rm \
		-v "$(CURDIR):/src" -w /src \
		emscripten/emsdk:latest \
		emcc $(WASM_SRC) $(CFLAGS) \
		-O2 -s MODULARIZE=1 -s EXPORT_ES6=1 -s SINGLE_FILE=1 \
		-s ENVIRONMENT=web,worker \
		-s EXPORT_NAME=createVariantEngineModule \
		-s EXPORTED_RUNTIME_METHODS='["cwrap","UTF8ToString"]' \
		-s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=67108864 -s STACK_SIZE=4194304 \
		-o $(WASM_DIR)/engine-$(VARIANT).js

wasm-all:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory wasm VARIANT=$$v || exit 1; \
	done

release: all
	@mkdir -p dist
	@for v in $(VARIANTS); do \
		tar -czf dist/variant-chess-engine-$$v-$(VERSION).tar.gz \
			-C bin engine-$$v engine-$$v-server; \
		echo "dist/variant-chess-engine-$$v-$(VERSION).tar.gz"; \
	done

clean:
	rm -rf bin

distclean: clean
	rm -rf dist
