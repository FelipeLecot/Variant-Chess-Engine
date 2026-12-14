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
CFLAGS += -Isrc -Ilibs/unity

ALL_SRC := $(wildcard src/*.c) src/variants/$(VARIANT)/variant.c

# Core: no entry point, no UCI loop, no test harness.
CORE_SRC := $(filter-out src/main.c src/test.c src/uci.c,$(ALL_SRC))

UCI_SRC := $(CORE_SRC) src/uci.c src/main.c
TEST_SRC := $(CORE_SRC) src/test.c libs/unity/unity.c

UCI_BIN := bin/engine-$(VARIANT)
TEST_BIN := bin/test-$(VARIANT)

# Measurement tools in tools/. Each one links the core of the selected variant.
TOOLS := perftsuite raybench magicgen match pieceval treedump texelfeat texelfit branching
TOOL_BINS := $(foreach t,$(TOOLS),bin/$(t)-$(VARIANT))

.PHONY: all build test all-tests tools release clean distclean

all:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory build VARIANT=$$v || exit 1; \
	done

build: $(UCI_BIN)

$(UCI_BIN): $(UCI_SRC) VERSION
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(UCI_SRC) $(LDFLAGS)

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

release: all
	@mkdir -p dist
	@for v in $(VARIANTS); do \
		tar -czf dist/variant-chess-engine-$$v-$(VERSION).tar.gz \
			-C bin engine-$$v; \
		echo "dist/variant-chess-engine-$$v-$(VERSION).tar.gz"; \
	done

clean:
	rm -rf bin

distclean: clean
	rm -rf dist
