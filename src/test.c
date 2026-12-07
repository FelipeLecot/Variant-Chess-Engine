#include "unity.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bitboard.h"
#include "board.h"
#include "config.h"
#include "engine.h"
#include "evaluation.h"
#include "engine_ops.h"
#include "fen.h"
#include "geometry.h"
#include "movegen.h"
#include "notation.h"
#include "perft.h"
#include "search.h"
#include "variant.h"

void setUp(void) {}
void tearDown(void) {}

static int expectedStartMoves(void) {
    if (strcmp(VARIANT_ID, "six") == 0) return 10;
    if (strcmp(VARIANT_ID, "shako") == 0) return 58;
    if (strcmp(VARIANT_ID, "horde") == 0) return 8;
    if (strcmp(VARIANT_ID, "doublechess") == 0) return 72;
    if (strcmp(VARIANT_ID, "berolina") == 0) return 30;
    if (strcmp(VARIANT_ID, "falconhunter") == 0) return 20;
    if (strcmp(VARIANT_ID, "kingofthehill") == 0) return 20;
    if (strcmp(VARIANT_ID, "threecheck") == 0) return 20;
    if (strcmp(VARIANT_ID, "all") == 0) return 29;
    if (strcmp(VARIANT_ID, "grasshopper") == 0) return 20;
    if (strcmp(VARIANT_ID, "chancellor") == 0) return 22;
    if (strcmp(VARIANT_ID, "archbishop") == 0) return 22;
    if (strcmp(VARIANT_ID, "amazon") == 0) return 22;
    if (strcmp(VARIANT_ID, "nightrider") == 0) return 24;
    if (strcmp(VARIANT_ID, "camel") == 0) return 20;
    if (strcmp(VARIANT_ID, "zebra") == 0) return 20;
    if (strcmp(VARIANT_ID, "cannon") == 0) return 22;
    return -1; /* generated start: only require a positive count */
}

static int mirrorSquare(int sq) {
    if (sq == SQ_NONE) return SQ_NONE;
    int file = BOARD_FILES - 1 - squareFile(sq);
    int rank = BOARD_RANKS - 1 - squareRank(sq);
    return fileRankSquare(file, rank);
}

static void test_bitboard_basics(void) {
    Bitboard board = bbEmptyValue();
    TEST_ASSERT_TRUE(bbIsEmpty(board));

    bbSetBit(&board, 0);
    bbSetBit(&board, NUM_SQUARES - 1);
    TEST_ASSERT_TRUE(bbTest(board, 0));
    TEST_ASSERT_TRUE(bbTest(board, NUM_SQUARES - 1));
    TEST_ASSERT_EQUAL_INT(2, bbPopcount(board));
    TEST_ASSERT_EQUAL_INT(0, bbLsb(board));

    bbClearBit(&board, 0);
    TEST_ASSERT_EQUAL_INT(NUM_SQUARES - 1, bbLsb(board));
    TEST_ASSERT_EQUAL_INT(1, bbPopcount(board));
}

static void test_start_fen_round_trip(void) {
    Board board = boardStart();
    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));

    if (VARIANT.rules.startMode == START_FIXED) {
        TEST_ASSERT_EQUAL_STRING(VARIANT.startFen, fen);
    } else {
        Board second = boardFromFen(fen);
        char again[FEN_MAX];
        boardToFen(&second, again, sizeof(again));
        TEST_ASSERT_EQUAL_STRING(fen, again);
    }
}

/* A fixed start that is not asymmetric by design must evaluate to 0: it is its
 * own 180-degree rotation. This catches a piece misplaced in the start FEN (the
 * Shako bishop/knight swap) and a term that reads a rule table the build does not
 * use (Berolina's missing pawn rules). */
static void test_start_position_is_symmetric(void) {
#if !defined(VARIANT_HORDE) && !defined(VARIANT_MAHARAJAH) \
    && !defined(VARIANT_CHESS960) && !defined(VARIANT_REALLYBADCHESS)
    Board board = boardStart();
    TEST_ASSERT_EQUAL_INT(0, evaluateWhite(&board));
#endif
}

static void test_start_position_pieces(void) {
    Board board = boardStart();
    TEST_ASSERT_TRUE(bbPopcount(board.all) > 0);
    TEST_ASSERT_EQUAL_INT(1, board.fullmoves);

    for (int color = 0; color < 2; color++) {
        bool anyKing = false;
        for (int king = 0; king < MAX_KINGS; king++)
            if (board.kingSquare[color][king] != SQ_NONE) anyKing = true;
        if (VARIANT.rules.kingless[color]) {
            TEST_ASSERT_FALSE(anyKing);
        } else {
            TEST_ASSERT_TRUE(anyKing);
        }
    }
}

static void test_start_legal_move_count(void) {
    Board board = boardStart();
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    int expected = expectedStartMoves();
    if (expected >= 0)
        TEST_ASSERT_EQUAL_INT(expected, count);
    else
        TEST_ASSERT_TRUE(count > 0);
}

static void test_incremental_hash_matches_recompute(void) {
    Board board = boardStart();
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);

    for (int i = 0; i < count; i++) {
        Board child = board;
        makeMove(&child, &moves[i]);
        TEST_ASSERT_EQUAL_UINT64(boardComputeHash(&child), child.hash);
    }
}

/* Every board shape has stored magics, so startup searches nothing. */
static void test_ray_magics_stored(void) {
    MagicStats stats = geometryMagicStats();
    TEST_ASSERT_EQUAL_INT(0, stats.raysSearched);
    TEST_ASSERT_EQUAL_INT(0, stats.extraBits);
}

/* The magic lookup equals a walk along the ray, for random occupancies. */
static void test_ray_magics_match_walk(void) {
    uint64_t rng = 99;
    for (int trial = 0; trial < 2000; trial++) {
        Bitboard occupancy = bbEmptyValue();
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
            if ((rng >> 33) % 100 < 35) bbSetBit(&occupancy, sq);
        }
        int sq = (int)((rng >> 20) % NUM_SQUARES);
        for (int g = 0; g < rayGroupCount(); g++) {
            for (int d = 0; d < rayGroupDirCount(g); d++) {
                const Ray *ray = rayAt(g, sq, d);
                Bitboard want = bbEmptyValue();
                for (int i = 0; i < ray->len; i++) {
                    bbSetBit(&want, ray->squares[i]);
                    if (bbTest(occupancy, ray->squares[i])) break;
                }
                Bitboard got = rayAttacks(g, sq, d, occupancy);
                TEST_ASSERT_EQUAL_MEMORY(&want, &got, sizeof(want));
            }
        }
    }
}

/* Positions that differ only in one rule field must not share a hash. */
static void test_hash_covers_variant_state(void) {
    static const char *const START = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    const char *other = NULL;
    if (strcmp(VARIANT_ID, "absorption") == 0) other = " ;a=a1=a";   /* rook + knight */
    if (strcmp(VARIANT_ID, "crazyhouse") == 0) other = " ;pr=d1";    /* promoted queen */
    if (strcmp(VARIANT_ID, "seirawan") == 0) other = " ;g=2,0";      /* b1 gate used */
    if (!other) return;

    char fen[FEN_MAX];
    snprintf(fen, sizeof(fen), "%s%s", START, other);
    Board plain = boardFromFen(START);
    Board changed = boardFromFen(fen);
    TEST_ASSERT_TRUE(plain.hash != changed.hash);
}

/* FEN without the two clock fields: equal keys here mean equal positions. */
static void fenWithoutClocks(const Board *board, char *out, size_t size) {
    char fen[FEN_MAX];
    boardToFen(board, fen, sizeof(fen));
    size_t used = 0;
    int field = 0;
    for (const char *p = fen; *p && used + 1 < size; p++) {
        if (*p == ' ') field++;
        if (field == 4 || field == 5) continue;
        out[used++] = *p;
    }
    out[used] = '\0';
}

/*
 * Random games, every ply: the incremental hash must equal a recomputation,
 * and two positions must share a hash exactly when they share a FEN. The
 * second check fails when a rule field is in the FEN but not in the hash.
 */
static void test_hash_tracks_every_rule_field(void) {
    enum { GAMES = 24, PLIES = 80, MAX_SEEN = GAMES * PLIES };
    static char seenFen[MAX_SEEN][FEN_MAX];
    static uint64_t seenHash[MAX_SEEN];
    int seen = 0;
    uint64_t rng = 12345;

    for (int game = 0; game < GAMES; game++) {
        Board board = boardFromFen(VARIANT.startFen);
        for (int ply = 0; ply < PLIES; ply++) {
            Move moves[MAX_MOVES];
            int count = generateLegalMoves(&board, moves, MAX_MOVES);
            if (count == 0 || gameStatus(&board, count) != GAME_ON) break;
            rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
            makeMove(&board, &moves[(rng >> 33) % (uint64_t)count]);
            TEST_ASSERT_EQUAL_UINT64(boardComputeHash(&board), board.hash);

            char key[FEN_MAX];
            fenWithoutClocks(&board, key, sizeof(key));
            for (int i = 0; i < seen; i++) {
                bool sameFen = strcmp(seenFen[i], key) == 0;
                bool sameHash = seenHash[i] == board.hash;
                if (sameFen != sameHash) {
                    printf("hash/FEN mismatch:\n  %s\n  %s\n", seenFen[i], key);
                    TEST_FAIL_MESSAGE("hash does not match FEN identity");
                }
            }
            if (seen < MAX_SEEN) {
                strcpy(seenFen[seen], key);
                seenHash[seen] = board.hash;
                seen++;
            }
        }
    }
}

static void test_uci_round_trip(void) {
    Board board = boardStart();
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);

    for (int i = 0; i < count; i++) {
        char text[16];
        moveToUci(&moves[i], text, sizeof(text));
        Move parsed;
        TEST_ASSERT_TRUE(parseUciMove(&board, text, &parsed));
        TEST_ASSERT_EQUAL_INT(moves[i].from, parsed.from);
        TEST_ASSERT_EQUAL_INT(moves[i].to, parsed.to);
        TEST_ASSERT_EQUAL_INT(moves[i].promotion, parsed.promotion);
        TEST_ASSERT_EQUAL_INT(moves[i].flags & MOVE_DROP, parsed.flags & MOVE_DROP);
    }
}

static void test_promotion_choices(void) {
    if (BOARD_FILES != 8 || BOARD_RANKS != 8) return;
    if (VARIANT.rules.cheskers || VARIANT.rules.duck) return;
    if (VARIANT.rules.promotionPool) return;
#if defined(VARIANT_SIX)
    Board board = boardFromFen("5k/P5/6/6/6/2K3 w - - 0 1");
    int from = fileRankSquare(0, 4);
    int to = fileRankSquare(0, 5);
    const PawnRules *rules = &VARIANT.pawns;
#elif defined(VARIANT_SHAKO)
    Board board = boardFromFen("9k/P9/10/10/10/10/10/10/10/K9 w - - 0 1");
    int from = fileRankSquare(0, 8);
    int to = fileRankSquare(0, 9);
    const PawnRules *rules = &VARIANT.pawns;
#else
    if (BOARD_FILES != 8 || BOARD_RANKS != 8) return;
    int pawnType = -1;
    const PawnRules *rules = NULL;
    if (pieceSpec(PIECE_PAWN)->present) {
        pawnType = PIECE_PAWN;
        rules = &VARIANT.pawns;
    } else if (pieceSpec(PIECE_BEROLINA)->present) {
        pawnType = PIECE_BEROLINA;
        rules = &VARIANT.berolinaPawns;
    }
    if (pawnType < 0 || !rules || rules->promotionTypeCount == 0) return;

    char fen[128];
    if (pawnType == PIECE_BEROLINA) {
        snprintf(fen, sizeof(fen), "7k/1%c6/8/8/8/8/8/7K w - - 0 1",
                 pieceSpec(pawnType)->letter);
    } else {
        snprintf(fen, sizeof(fen), "7k/%c7/8/8/8/8/8/7K w - - 0 1",
                 pieceSpec(pawnType)->letter);
    }
    Board board = boardFromFen(fen);
    int from = fileRankSquare(pawnType == PIECE_BEROLINA ? 1 : 0, BOARD_RANKS - 2);
    int to = fileRankSquare(0, BOARD_RANKS - 1);
#endif

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    int promotions = 0;
    for (int i = 0; i < count; i++)
        if (moves[i].from == from && moves[i].to == to) promotions++;

    /* Only declared pieces can be promoted to. */
    int expected = 0;
    for (int i = 0; i < rules->promotionTypeCount; i++)
        if (piecePresent(rules->promotionTypes[i])) expected++;
    TEST_ASSERT_EQUAL_INT(expected, promotions);
}

static void test_checkmate_and_stalemate(void) {
    if (VARIANT.rules.winCondition != WIN_STANDARD) return;
    if (VARIANT.rules.duck) return;
#if defined(VARIANT_SIX)
    Board mate = boardFromFen("kQ4/2K3/6/6/6/6 b - - 0 1");
    Board stale = boardFromFen("k5/2Q3/2K3/6/6/6 b - - 0 1");
#elif defined(VARIANT_SHAKO)
    Board mate = boardFromFen("kQ8/2K7/10/10/10/10/10/10/10/10 b - - 0 1");
    Board stale = boardFromFen("k9/2Q7/2K7/10/10/10/10/10/10/10 b - - 0 1");
#else
    if (BOARD_FILES != 8 || BOARD_RANKS != 8) return;
    char mateFen[128];
    char staleFen[128];
    if (!pieceSpec(PIECE_QUEEN)->present) return;
    snprintf(mateFen, sizeof(mateFen), "kQ6/2K5/8/8/8/8/8/8 b - - 0 1");
    snprintf(staleFen, sizeof(staleFen), "k7/2Q5/2K5/8/8/8/8/8 b - - 0 1");
    Board mate = boardFromFen(mateFen);
    Board stale = boardFromFen(staleFen);
#endif

    Move moves[MAX_MOVES];
    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&mate, moves, MAX_MOVES));
    TEST_ASSERT_TRUE(inCheck(&mate, BLACK));
    TEST_ASSERT_EQUAL_INT(WHITE_WIN, gameStatus(&mate, 0));

    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&stale, moves, MAX_MOVES));
    TEST_ASSERT_FALSE(inCheck(&stale, BLACK));
    TEST_ASSERT_EQUAL_INT(GAME_DRAW, gameStatus(&stale, 0));
}

static Board mirrorBoard(const Board *source) {
    Board mirror;
    boardClear(&mirror);

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = source->squares[sq];
        if (code == SQUARE_EMPTY) continue;

        int to = mirrorSquare(sq);
        mirror.squares[to] = (uint8_t)pieceCode(pieceCodeColor(code) ^ 1,
                                               pieceCodeType(code));
    }

    mirror.turn = (uint8_t)(source->turn ^ 1);
    mirror.castling = 0;
    for (int color = 0; color < 2; color++) {
        for (int king = 0; king < MAX_KINGS; king++) {
            for (int side = 0; side < 2; side++) {
                if (source->castling & VARIANT.castling.rightBit[color][king][side])
                    mirror.castling |= VARIANT.castling.rightBit[color ^ 1][king][side ^ 1];
            }
            mirror.castlingKingHome[color ^ 1][king] =
                (int16_t)mirrorSquare(source->castlingKingHome[color][king]);
            for (int side = 0; side < 2; side++)
                mirror.castlingRookHome[color ^ 1][king][side ^ 1] =
                    (int16_t)mirrorSquare(source->castlingRookHome[color][king][side]);
        }
        mirror.checkCount[color ^ 1] = source->checkCount[color];
        mirror.lostMajors[color ^ 1] = source->lostMajors[color];
        for (int f = 0; f < 2; f++)
            mirror.fairyInHand[color ^ 1][f] = source->fairyInHand[color][f];
        for (int slot = 0; slot < 2; slot++) {
            mirror.musketeerType[color ^ 1][slot] = source->musketeerType[color][slot];
            int gate = source->musketeerGate[color][slot];
            mirror.musketeerGate[color ^ 1][slot] =
                gate == SQ_NONE ? SQ_NONE : (int8_t)(BOARD_FILES - 1 - gate);
        }
    }
    mirror.epSquare = (int16_t)mirrorSquare(source->epSquare);
    mirror.epVictimSquare = (int16_t)mirrorSquare(source->epVictimSquare);
    mirror.epTargets = bbEmptyValue();
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        if (bbTest(source->epTargets, sq))
            bbSetBit(&mirror.epTargets, mirrorSquare(sq));
    mirror.halfmoves = source->halfmoves;
    mirror.fullmoves = source->fullmoves;

    boardRecompute(&mirror);
    return mirror;
}

static void test_mirror_perft(void) {
    /* Chess960 castling destinations are fixed g/c files, so a horizontal
     * mirror is not a symmetric castling position. Kingless/elimination modes
     * are intentionally asymmetric between the two sides. */
    if (VARIANT.rules.startMode == START_CHESS960) return;
    if (VARIANT.rules.kingless[WHITE] || VARIANT.rules.kingless[BLACK]) return;
    if (VARIANT.castling.customTargets) return;
    if (VARIANT.rules.duck || VARIANT.rules.cheskers || VARIANT.rules.absorption
        || VARIANT.rules.seirawan || VARIANT.rules.atomic
        || VARIANT.rules.andernach || VARIANT.rules.crazyhouse
        || VARIANT.pawns.freeAdvance || VARIANT.rules.stratomic) return;

    Board board = boardStart();

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    TEST_ASSERT_TRUE(count > 0);
    makeMove(&board, &moves[0]);

    Board mirror = mirrorBoard(&board);
    TEST_ASSERT_EQUAL_UINT64(perft(&board, 2), perft(&mirror, 2));
    TEST_ASSERT_EQUAL_UINT64(perft(&board, 3), perft(&mirror, 3));
}

static void test_perft_start(void) {
    Board board = boardStart();
    int expected = expectedStartMoves();
    uint64_t d1 = perft(&board, 1);
    if (expected >= 0)
        TEST_ASSERT_EQUAL_UINT64((uint64_t)expected, d1);
    else
        TEST_ASSERT_TRUE(d1 > 0);
    TEST_ASSERT_TRUE(perft(&board, 2) > 0);

    if (strcmp(VARIANT_ID, "six") == 0) {
        TEST_ASSERT_EQUAL_UINT64(100, perft(&board, 2));
        TEST_ASSERT_EQUAL_UINT64(1212, perft(&board, 3));
        TEST_ASSERT_EQUAL_UINT64(14332, perft(&board, 4));
    } else if (strcmp(VARIANT_ID, "shako") == 0) {
        TEST_ASSERT_EQUAL_UINT64(3364, perft(&board, 2));
        TEST_ASSERT_EQUAL_UINT64(185938, perft(&board, 3));
    }
}

static void test_json_legal_moves(void) {
    char *json = engineLegalMoves("{\"position\":\"\"}");
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"moves\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"generatedBy\""));
    free(json);
}

static void test_json_apply_move(void) {
    Board board = boardStart();
    char start[FEN_MAX];
    boardToFen(&board, start, sizeof(start));

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    TEST_ASSERT_TRUE(count > 0);

    char notation[16];
    moveToUci(&moves[0], notation, sizeof(notation));

    char request[1024];
    snprintf(request, sizeof(request),
             "{\"position\":\"%s\",\"notation\":\"%s\"}", start, notation);

    char *json = engineApplyMove(request);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"sideToMove\""));
    TEST_ASSERT_NULL(strstr(json, "\"error\""));
    free(json);
}

static void test_json_rejects_illegal_move(void) {
    char *json = engineApplyMove("{\"position\":\"\",\"notation\":\"a1a1\"}");
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "illegal-or-unknown-move"));
    free(json);
}

static void test_json_apply_move_threefold(void) {
    /* The editor-only `all` build shares FEN letters between several piece
     * types (O/W/X/M), so a history FEN does not round-trip to the same hash.
     * It is not a served game mode and never uses repetition. */
    if (strcmp(VARIANT_ID, "all") == 0) return;

    Board board = boardStart();
    char start[FEN_MAX];
    boardToFen(&board, start, sizeof(start));

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    TEST_ASSERT_TRUE(count > 0);

    Board after = board;
    makeMove(&after, &moves[0]);
    char result[FEN_MAX];
    boardToFen(&after, result, sizeof(result));

    char notation[16];
    moveToUci(&moves[0], notation, sizeof(notation));

    char request[FEN_MAX * 4];
    snprintf(request, sizeof(request),
             "{\"position\":\"%s\",\"notation\":\"%s\",\"history\":[\"%s\",\"%s\"]}",
             start, notation, result, result);

    char *json = engineApplyMove(request);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"gameOver\":\"draw\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "threefold-repetition"));
    free(json);
}

static void test_json_analyze(void) {
    Board board = boardStart();
    char start[FEN_MAX];
    boardToFen(&board, start, sizeof(start));

    char request[1024];
    snprintf(request, sizeof(request),
             "{\"position\":\"%s\",\"depth\":1}", start);

    char *json = engineAnalyze(request);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"completedDepth\":1"));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"evaluationCentipawns\""));
    free(json);
}

/* ---- variant-specific rules ---- */

static void test_falcon_hunter_entry(void) {
    if (!VARIANT.rules.falconHunter) return;

    Board board = boardFromFen(
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/R1BQKBNR w KQkq - 0 1 ;fh=1111;lm=1,0");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "f@b1", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_DROP);
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_FALCON, boardPieceType(&board, fileRankSquare(1, 0)));

    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));
    TEST_ASSERT_NOT_NULL(strstr(fen, ";fh=0111"));
}

static void test_chess960_castling(void) {
    if (VARIANT.rules.startMode != START_CHESS960) return;

    Board board = boardFromFen("4k3/8/8/8/8/8/8/RK5R w HA - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "b1a1", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_KING, boardPieceType(&board, fileRankSquare(2, 0)));
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&board, fileRankSquare(3, 0)));
}

static void test_berolina_pawn(void) {
    if (!pieceSpec(PIECE_BEROLINA)->present) return;

    Board board = boardFromFen("4k3/8/8/8/8/8/4D3/4K3 w - - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e2d3", &move));
    TEST_ASSERT_FALSE(move.flags & MOVE_CAPTURE);
    TEST_ASSERT_FALSE(parseUciMove(&board, "e2e3", &move));

    /* It cannot capture diagonally. */
    board = boardFromFen("4k3/8/8/8/8/3d4/4D3/4K3 w - - 0 1");
    TEST_ASSERT_FALSE(parseUciMove(&board, "e2d3", &move));

    /* It captures straight forward. */
    board = boardFromFen("4k3/8/8/8/8/4d3/4D3/4K3 w - - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&board, "e2e3", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CAPTURE);
}

static void test_standard_en_passant(void) {
    if (BOARD_FILES != 8 || BOARD_RANKS != 8 || !pieceSpec(PIECE_PAWN)->present) return;
    if (VARIANT.rules.cheskers) return;

    Board board = boardFromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e5d6", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_ENPASSANT);
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, boardPieceAt(&board, fileRankSquare(3, 4)));
    TEST_ASSERT_EQUAL_INT(PIECE_PAWN, boardPieceType(&board, fileRankSquare(3, 5)));
}

static void test_berolina_en_passant(void) {
    if (!pieceSpec(PIECE_BEROLINA)->present) return;

    Board board = boardFromFen("4k3/8/8/8/2d5/8/1D6/4K3 w - - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "b2d4", &move));
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(2, 2), board.epSquare);
    TEST_ASSERT_TRUE(parseUciMove(&board, "c4c3", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_ENPASSANT);
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_BEROLINA, boardPieceType(&board, fileRankSquare(2, 2)));
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, boardPieceAt(&board, fileRankSquare(3, 3)));
}

static void test_double_chess_pawns(void) {
    if (strcmp(VARIANT_ID, "doublechess") != 0) return;

    Board board = boardFromFen(
        "4k11/16/16/16/16/16/3p12/16/16/16/4P11/4K11 w - - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e2e6", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_DOUBLE_PUSH);

    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(BLACK, after.turn);
    TEST_ASSERT_EQUAL_INT(3, bbPopcount(after.epTargets));
    TEST_ASSERT_TRUE(bbTest(after.epTargets, fileRankSquare(4, 2))); /* e3 */
    TEST_ASSERT_TRUE(bbTest(after.epTargets, fileRankSquare(4, 3))); /* e4 */
    TEST_ASSERT_TRUE(bbTest(after.epTargets, fileRankSquare(4, 4))); /* e5 */
    TEST_ASSERT_EQUAL_INT(fileRankSquare(4, 5), after.epVictimSquare); /* e6 */

    Move ep;
    TEST_ASSERT_TRUE(parseUciMove(&after, "d6e5", &ep));
    TEST_ASSERT_TRUE(ep.flags & MOVE_ENPASSANT);
    Board captured = after;
    makeMove(&captured, &ep);
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, captured.squares[fileRankSquare(4, 5)]);
}

static void test_wildebeest_free_advance(void) {
    if (strcmp(VARIANT_ID, "wildebeest") != 0) return;

    /* Each side counts its own half from its side of the board: White stops
     * on rank 5, Black stops on rank 6. */
    Board black = boardFromFen(
        "5k5/p10/11/11/11/11/11/11/11/5K5 b - - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&black, "a9a6", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_DOUBLE_PUSH);
    TEST_ASSERT_FALSE(parseUciMove(&black, "a9a5", &move));
    TEST_ASSERT_TRUE(parseUciMove(&black, "a9a8", &move));

    Board white = boardFromFen(
        "5k5/11/11/11/11/11/11/11/P10/5K5 w - - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&white, "a2a5", &move));
    TEST_ASSERT_FALSE(parseUciMove(&white, "a2a6", &move));

    /* An occupied square ends the advance, and every crossed square can be
     * captured en passant. */
    Board blocked = boardFromFen(
        "5k5/p10/11/P10/11/11/11/11/11/5K5 b - - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&blocked, "a9a8", &move));
    TEST_ASSERT_FALSE(parseUciMove(&blocked, "a9a7", &move));

    TEST_ASSERT_TRUE(parseUciMove(&white, "a2a5", &move));
    Board after = white;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(2, bbPopcount(after.epTargets));
    TEST_ASSERT_TRUE(bbTest(after.epTargets, fileRankSquare(0, 2))); /* a3 */
    TEST_ASSERT_TRUE(bbTest(after.epTargets, fileRankSquare(0, 3))); /* a4 */
    TEST_ASSERT_EQUAL_INT(fileRankSquare(0, 4), after.epVictimSquare); /* a5 */
}

static void test_double_chess_two_kings(void) {
    if (strcmp(VARIANT_ID, "doublechess") != 0) return;

    /* e12 is mated. The m12 king still exists, but every move it could make
     * leaves e12 in check, so the side has no legal move and loses. */
    Board board = boardFromFen(
        "4k7k3/3QQQ10/4K11/16/16/16/16/16/16/16/16/16 b - - 0 1");
    Move moves[MAX_MOVES];
    TEST_ASSERT_EQUAL_INT(2, bbPopcount(board.pieces[BLACK][PIECE_KING]));
    TEST_ASSERT_TRUE(inCheck(&board, BLACK));
    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&board, moves, MAX_MOVES));
    TEST_ASSERT_EQUAL_INT(WHITE_WIN, gameStatus(&board, 0));
}

static void test_double_chess_castling(void) {
    if (strcmp(VARIANT_ID, "doublechess") != 0) return;

    Board board = boardFromFen(
        "4k11/16/16/16/16/16/16/16/16/16/16/4K2R8 w H - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e1g1", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(6, 0), after.kingSquare[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(5, 0)));
}

static void test_embassy_castling(void) {
    if (strcmp(VARIANT_ID, "embassy") != 0) return;

    /* Kingside: king e1-h1, rook j1-g1. Queenside: e1-b1, a1-c1. */
    Board board = boardFromFen(
        "4k5/10/10/10/10/10/10/R3K4R w KQ - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e1h1", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(7, 0), after.kingSquare[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(6, 0)));

    board = boardFromFen("4k5/10/10/10/10/10/10/R3K4R w KQ - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&board, "e1b1", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(1, 0), after.kingSquare[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(2, 0)));

    /* Black mirrors both wings. */
    board = boardFromFen("r3k4r/10/10/10/10/10/10/4K5 b kq - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&board, "e8h8", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(7, 7), after.kingSquare[BLACK][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(6, 7)));

    board = boardFromFen("r3k4r/10/10/10/10/10/10/4K5 b kq - 0 1");
    TEST_ASSERT_TRUE(parseUciMove(&board, "e8b8", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);
    after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(fileRankSquare(1, 7), after.kingSquare[BLACK][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(2, 7)));
}

static void test_musketeer_gating(void) {
    if (strcmp(VARIANT_ID, "musketeer") != 0) return;

    Board board = boardFromFen(
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;m=Cb,Sd,cg,sf");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "b1c3", &move));
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_CANNON, boardPieceType(&after, fileRankSquare(1, 0)));
    TEST_ASSERT_EQUAL_INT(PIECE_CANNON, after.musketeerType[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(SQ_NONE, after.musketeerGate[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(PIECE_LEOPARD, after.musketeerType[WHITE][1]);

    char fen[FEN_MAX];
    boardToFen(&after, fen, sizeof(fen));
    Board again = boardFromFen(fen);
    TEST_ASSERT_EQUAL_INT(PIECE_CANNON, again.musketeerType[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(SQ_NONE, again.musketeerGate[WHITE][0]);
}

static void test_musketeer_gate_loss(void) {
    if (strcmp(VARIANT_ID, "musketeer") != 0) return;

    Board board = boardFromFen(
        "4k3/8/8/8/8/8/b7/1N2K3 b - - 0 1 ;m=Cb,Sd,-,-");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "a2b1", &move));
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_CANNON, after.musketeerType[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(SQ_NONE, after.musketeerGate[WHITE][0]);
}

static void test_musketeer_promotion(void) {
    if (strcmp(VARIANT_ID, "musketeer") != 0) return;

    Board board = boardFromFen(
        "4k3/1P6/8/8/8/8/8/4K3 w - - 0 1 ;m=Sb,Td,-,-");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "b7b8s", &move));
    TEST_ASSERT_EQUAL_INT(PIECE_LEOPARD, move.promotion);
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_LEOPARD, boardPieceType(&after, fileRankSquare(1, 7)));
}

static void test_musketeer_king_gate_check(void) {
    if (strcmp(VARIANT_ID, "musketeer") != 0) return;

    /* Moving out of check without capturing the attacker loses the gate. */
    Board board = boardFromFen(
        "4k3/8/8/8/7q/8/8/4K3 w - - 0 1 ;m=Se,-,-,-");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "e1d2", &move));
    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_LEOPARD, after.musketeerType[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(SQ_NONE, after.musketeerGate[WHITE][0]);
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, after.squares[fileRankSquare(4, 0)]);

    /* Capturing the attacker still gates. */
    board = boardFromFen("4k3/8/8/8/8/8/4q3/4K3 w - - 0 1 ;m=Se,-,-,-");
    TEST_ASSERT_TRUE(parseUciMove(&board, "e1e2", &move));
    after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_LEOPARD, boardPieceType(&after, fileRankSquare(4, 0)));
}

static void test_musketeer_random_setup(void) {
    if (strcmp(VARIANT_ID, "musketeer") != 0) return;

    Board board = boardStartMusketeerRandom();
    TEST_ASSERT_NOT_EQUAL(PIECE_NONE, board.musketeerType[WHITE][0]);
    TEST_ASSERT_NOT_EQUAL(PIECE_NONE, board.musketeerType[WHITE][1]);
    TEST_ASSERT_NOT_EQUAL(PIECE_NONE, board.musketeerType[BLACK][0]);
    TEST_ASSERT_NOT_EQUAL(PIECE_NONE, board.musketeerType[BLACK][1]);
    TEST_ASSERT_NOT_EQUAL(board.musketeerGate[WHITE][0], board.musketeerGate[WHITE][1]);
    TEST_ASSERT_NOT_EQUAL(board.musketeerGate[BLACK][0], board.musketeerGate[BLACK][1]);

    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));
    Board again = boardFromFen(fen);
    for (int color = 0; color < 2; color++) {
        for (int slot = 0; slot < 2; slot++) {
            TEST_ASSERT_EQUAL_INT(board.musketeerType[color][slot],
                                  again.musketeerType[color][slot]);
            TEST_ASSERT_EQUAL_INT(board.musketeerGate[color][slot],
                                  again.musketeerGate[color][slot]);
        }
    }
}

static void test_fairy_movement(void) {
    if (BOARD_FILES != 8 || BOARD_RANKS != 8) return;
    Move move;
    char fen[128];

    if (pieceSpec(PIECE_GRASSHOPPER)->present && pieceSpec(PIECE_PAWN)->present) {
        Board board = boardFromFen("k7/8/8/4P3/4G3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e6", &move));
        TEST_ASSERT_FALSE(parseUciMove(&board, "e4e5", &move));
    }

    if (pieceSpec(PIECE_NIGHTRIDER)->present) {
        Board board = boardFromFen("k7/8/8/8/4I3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f6", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4c5", &move));
    }

    if (pieceSpec(PIECE_FALCON)->present) {
        Board board = boardFromFen("k7/8/8/8/4F3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f5", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e3", &move));
        TEST_ASSERT_FALSE(parseUciMove(&board, "e4e5", &move));
    }

    if (pieceSpec(PIECE_HUNTER)->present) {
        Board board = boardFromFen("k7/8/8/8/4H3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e5", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4d3", &move));
        TEST_ASSERT_FALSE(parseUciMove(&board, "e4f5", &move));
    }

    if (pieceSpec(PIECE_CHANCELLOR)->present) {
        char fen[64];
        snprintf(fen, sizeof(fen), "k7/8/8/8/4%c3/8/8/7K w - - 0 1",
                 pieceSpec(PIECE_CHANCELLOR)->letter);
        Board board = boardFromFen(fen);
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e8", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f6", &move));
    }

    if (pieceSpec(PIECE_ARCHBISHOP)->present) {
        char fen[64];
        snprintf(fen, sizeof(fen), "k7/8/8/8/4%c3/8/8/7K w - - 0 1",
                 pieceSpec(PIECE_ARCHBISHOP)->letter);
        Board board = boardFromFen(fen);
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4h7", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f6", &move));
    }

    if (pieceSpec(PIECE_AMAZON)->present) {
        Board board = boardFromFen("k7/8/8/8/4Z3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e8", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4h7", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f6", &move));
    }

    if (pieceSpec(PIECE_CAMEL)->present) {
        Board board = boardFromFen("k7/8/8/8/4M3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f7", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4h5", &move));
    }

    if (pieceSpec(PIECE_ZEBRA)->present) {
        Board board = boardFromFen("k7/8/8/8/4J3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4g7", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4h6", &move));
    }

    if (pieceSpec(PIECE_WAZIR)->present) {
        Board board = boardFromFen("k7/8/8/8/4W3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e5", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4d4", &move));
        TEST_ASSERT_FALSE(parseUciMove(&board, "e4f5", &move));
    }

    if (pieceSpec(PIECE_FERZ)->present) {
        Board board = boardFromFen("k7/8/8/8/4X3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f5", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4d3", &move));
        TEST_ASSERT_FALSE(parseUciMove(&board, "e4e5", &move));
    }

    if (pieceSpec(PIECE_COMMONER)->present) {
        Board board = boardFromFen("k7/8/8/8/4O3/8/8/7K w - - 0 1");
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4e5", &move));
        TEST_ASSERT_TRUE(parseUciMove(&board, "e4f5", &move));
    }

    (void)fen;
}

static void test_elimination_result(void) {
    if (VARIANT.rules.winCondition != WIN_ELIMINATION) return;
    Board board = boardFromFen("4k3/8/8/8/8/8/8/8 w - - 0 1");
    TEST_ASSERT_EQUAL_INT(BLACK_WIN, gameStatus(&board, 0));
}

static void test_king_of_the_hill_result(void) {
    if (VARIANT.rules.winCondition != WIN_KING_OF_THE_HILL) return;
    Board board = boardFromFen("4k3/8/8/8/8/3K4/8/8 w - - 0 1");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "d3d4", &move));
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(WHITE_WIN, gameStatus(&board, 1));
}

/* Regression: a mate in two used to outscore a mate in one because quiescence
 * returned bare MATE_SCORE, so the engine shuffled instead of mating. */
static void test_king_of_the_hill_prefers_mate(void) {
    if (VARIANT.rules.winCondition != WIN_KING_OF_THE_HILL) return;

    Board board = boardFromFen("K5k1/P3q3/1q6/8/8/2r5/8/8 b - - 11 83");
    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = 3;

    SearchResult result;
    searchPosition(&board, &limits, &result);
    TEST_ASSERT_TRUE(result.haveMove);

    Board after = board;
    makeMove(&after, &result.bestMove);
    Move replies[MAX_MOVES];
    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&after, replies, MAX_MOVES));
    TEST_ASSERT_TRUE(inCheck(&after, after.turn));
}

static void test_three_check_result(void) {
    if (VARIANT.rules.winCondition != WIN_THREE_CHECK) return;
    Board board = boardFromFen("4k3/8/8/8/8/8/8/4K2R w - - 0 1 ;checks=20");
    Move move;
    TEST_ASSERT_TRUE(parseUciMove(&board, "h1h8", &move));
    makeMove(&board, &move);
    TEST_ASSERT_EQUAL_INT(WHITE_WIN, gameStatus(&board, 1));
}

static void test_all_pieces_present(void) {
    if (strcmp(VARIANT_ID, "all") != 0) return;
    Board board = boardStart();
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        TEST_ASSERT_TRUE(pieceSpec(type)->present);
        /* The fixed showcase position predates the Musketeer pieces; the
         * editor can still place them, so only the original glyphs must be on
         * the start board. */
        if (type < PIECE_LEOPARD) {
            TEST_ASSERT_TRUE(bbPopcount(board.pieces[WHITE][type]) > 0);
            TEST_ASSERT_TRUE(bbPopcount(board.pieces[BLACK][type]) > 0);
        }
    }
}

static void test_really_bad_chess_start(void) {
    if (VARIANT.rules.startMode != START_RANDOM_ARMY) return;
    for (int i = 0; i < 5; i++) {
        Board board = boardStart();
        TEST_ASSERT_EQUAL_INT(1, boardCountPieces(&board, WHITE, PIECE_KING));
        TEST_ASSERT_EQUAL_INT(1, boardCountPieces(&board, BLACK, PIECE_KING));
        TEST_ASSERT_TRUE(boardCountPieces(&board, WHITE, PIECE_PAWN) >= 8);
        TEST_ASSERT_TRUE(boardCountPieces(&board, BLACK, PIECE_PAWN) >= 8);
        TEST_ASSERT_FALSE(inCheck(&board, WHITE));
        TEST_ASSERT_FALSE(inCheck(&board, BLACK));
    }
}

int main(void) {
    engineInit();

    UNITY_BEGIN();
    RUN_TEST(test_bitboard_basics);
    RUN_TEST(test_start_fen_round_trip);
    RUN_TEST(test_start_position_pieces);
    RUN_TEST(test_start_position_is_symmetric);
    RUN_TEST(test_start_legal_move_count);
    RUN_TEST(test_incremental_hash_matches_recompute);
    RUN_TEST(test_hash_tracks_every_rule_field);
    RUN_TEST(test_hash_covers_variant_state);
    RUN_TEST(test_ray_magics_stored);
    RUN_TEST(test_ray_magics_match_walk);
    RUN_TEST(test_uci_round_trip);
    RUN_TEST(test_promotion_choices);
    RUN_TEST(test_checkmate_and_stalemate);
    RUN_TEST(test_mirror_perft);
    RUN_TEST(test_perft_start);
    RUN_TEST(test_json_legal_moves);
    RUN_TEST(test_json_apply_move);
    RUN_TEST(test_json_rejects_illegal_move);
    RUN_TEST(test_json_apply_move_threefold);
    RUN_TEST(test_json_analyze);
    RUN_TEST(test_falcon_hunter_entry);
    RUN_TEST(test_chess960_castling);
    RUN_TEST(test_berolina_pawn);
    RUN_TEST(test_standard_en_passant);
    RUN_TEST(test_berolina_en_passant);
    RUN_TEST(test_double_chess_pawns);
    RUN_TEST(test_wildebeest_free_advance);
    RUN_TEST(test_double_chess_two_kings);
    RUN_TEST(test_double_chess_castling);
    RUN_TEST(test_embassy_castling);
    RUN_TEST(test_musketeer_gating);
    RUN_TEST(test_musketeer_gate_loss);
    RUN_TEST(test_musketeer_promotion);
    RUN_TEST(test_musketeer_king_gate_check);
    RUN_TEST(test_musketeer_random_setup);
    RUN_TEST(test_fairy_movement);
    RUN_TEST(test_elimination_result);
    RUN_TEST(test_king_of_the_hill_result);
    RUN_TEST(test_king_of_the_hill_prefers_mate);
    RUN_TEST(test_three_check_result);
    RUN_TEST(test_all_pieces_present);
    RUN_TEST(test_really_bad_chess_start);

    engineShutdown();
    return UNITY_END();
}
