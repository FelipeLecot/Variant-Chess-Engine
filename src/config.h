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
#elif defined(VARIANT_HORDE)
#define VARIANT_ID   "horde"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_DUNSANY)
#define VARIANT_ID   "dunsany"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_BEROLINA)
#define VARIANT_ID   "berolina"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_FALCONHUNTER)
#define VARIANT_ID   "falconhunter"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_CHESS960)
#define VARIANT_ID   "chess960"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_REALLYBADCHESS)
#define VARIANT_ID   "reallybadchess"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_KINGOFTHEHILL)
#define VARIANT_ID   "kingofthehill"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_THREECHECK)
#define VARIANT_ID   "threecheck"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_ALL)
#define VARIANT_ID   "all"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_GRASSHOPPER)
#define VARIANT_ID   "grasshopper"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_CHANCELLOR)
#define VARIANT_ID   "chancellor"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_ARCHBISHOP)
#define VARIANT_ID   "archbishop"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_AMAZON)
#define VARIANT_ID   "amazon"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_NIGHTRIDER)
#define VARIANT_ID   "nightrider"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_CAMEL)
#define VARIANT_ID   "camel"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_ZEBRA)
#define VARIANT_ID   "zebra"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#elif defined(VARIANT_CANNON)
#define VARIANT_ID   "cannon"
#define BOARD_FILES  8
#define BOARD_RANKS  8
#else
#error "Select a variant with -DVARIANT_<NAME> (make VARIANT=...)"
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
