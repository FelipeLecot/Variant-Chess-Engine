CC ?= cc

VARIANT ?= six
VARIANT_UPPER := $(shell echo $(VARIANT) | tr 'a-z' 'A-Z')
VERSION := $(shell cat VERSION 2>/dev/null || echo 0.0.0-dev)
VERSION_DEFINE := -DENGINE_VERSION='"$(VERSION)"'

CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function
CFLAGS += -D_POSIX_C_SOURCE=200809L
CFLAGS += -DVARIANT_$(VARIANT_UPPER) $(VERSION_DEFINE)
CFLAGS += -Isrc -Ilibs/unity

CORE_SRC := $(filter-out src/main.c src/test.c,$(wildcard src/*.c))
CORE_SRC += src/variants/$(VARIANT)/variant.c

VARIANTS := six shako

BIN := bin/engine-$(VARIANT)
TEST_BIN := bin/test-$(VARIANT)

.PHONY: all build test all-tests release clean distclean

all:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory build VARIANT=$$v || exit 1; \
	done

build: $(BIN)

$(BIN): $(CORE_SRC) src/main.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(CORE_SRC) src/main.c $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(CORE_SRC) src/test.c libs/unity/unity.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(CORE_SRC) src/test.c libs/unity/unity.c $(LDFLAGS)

all-tests:
	@for v in $(VARIANTS); do \
		$(MAKE) --no-print-directory test VARIANT=$$v || exit 1; \
	done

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
