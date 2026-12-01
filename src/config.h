#ifndef CONFIG_H
#define CONFIG_H

/*
 * Compile-time variant selection.
 *
 * One binary per variant (the same model cubed-chess uses for BOARD_SIZE).
 * The variant file supplies every geometry and rule table; the rest of the
 * engine is variant-agnostic.
 *
 * Build with:
 *   make VARIANT=six
 *   make VARIANT=shako
 */

#if defined(VARIANT_SIX)
#define VARIANT_ID   "six"
#define BOARD_FILES  6
#define BOARD_RANKS  6
#elif defined(VARIANT_SHAKO)
#define VARIANT_ID   "shako"
#define BOARD_FILES  10
#define BOARD_RANKS  10
#else
#error "Select a variant: -DVARIANT_SIX or -DVARIANT_SHAKO (make VARIANT=...)"
#endif

#define NUM_SQUARES (BOARD_FILES * BOARD_RANKS)

/* Number of 64-bit words needed for one bitboard. */
#define BB_WORDS ((NUM_SQUARES + 63) / 64)

/* Hard cap on generated moves from one position. Shako's widest legal
 * positions stay well under this. */
#define MAX_MOVES 256

#define MAX_SEARCH_DEPTH 64

/* Longest straight/diagonal ray on a rectangular board. A ray never contains
 * the source square, so the longest one has MAX_RAY_LEN - 1 squares. */
#define MAX_RAY_LEN ((BOARD_FILES > BOARD_RANKS) ? BOARD_FILES : BOARD_RANKS)

/* A ray's blocker pattern excludes its endpoint (always attacked), so a ray of
 * length L needs L-1 bits. The longest L is MAX_RAY_LEN - 1. */
#define MAX_RAY_PATTERN_BITS ((MAX_RAY_LEN > 2) ? (MAX_RAY_LEN - 2) : 1)
#define MAX_RAY_PATTERNS     (1u << MAX_RAY_PATTERN_BITS)

/* Bounds for variant-provided direction / leap / ray group tables. */
#define MAX_DIRECTIONS   16
#define MAX_LEAP_GROUPS  8
#define MAX_RAY_GROUPS   8

/* Bumped by the release tag; the Makefile reads VERSION and overrides this. */
#ifndef ENGINE_VERSION
#define ENGINE_VERSION "0.0.0-dev"
#endif

#ifndef ENGINE_NAME
#define ENGINE_NAME "Variant Chess Engine"
#endif

#endif
