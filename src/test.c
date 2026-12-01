#include "unity.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bitboard.h"
#include "board.h"
#include "engine.h"
#include "engine_ops.h"
#include "fen.h"
#include "geometry.h"
#include "movegen.h"
#include "notation.h"
#include "perft.h"
#include "variant.h"

void setUp(void) {}
void tearDown(void) {}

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
    TEST_ASSERT_EQUAL_STRING(VARIANT.startFen, fen);
}

static void test_start_position_pieces(void) {
    Board board = boardStart();
#if defined(VARIANT_SIX)
    TEST_ASSERT_EQUAL_INT(24, bbPopcount(board.all));
#elif defined(VARIANT_SHAKO)
    TEST_ASSERT_EQUAL_INT(44, bbPopcount(board.all));
#endif
    TEST_ASSERT_NOT_EQUAL(SQ_NONE, board.kingSquare[WHITE]);
    TEST_ASSERT_NOT_EQUAL(SQ_NONE, board.kingSquare[BLACK]);
    TEST_ASSERT_EQUAL_INT(1, board.fullmoves);
}

#if defined(VARIANT_SIX)
#define EXPECTED_START_MOVES 16
#elif defined(VARIANT_SHAKO)
#define EXPECTED_START_MOVES 58
#else
#define EXPECTED_START_MOVES 0
#endif

static void test_start_legal_move_count(void) {
    Board board = boardStart();
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    TEST_ASSERT_EQUAL_INT(EXPECTED_START_MOVES, count);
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
    }
}

static void test_promotion_choices(void) {
#if defined(VARIANT_SHAKO)
    Board board = boardFromFen("9k/P9/10/10/10/10/10/10/10/K9 w - - 0 1");
    int from = fileRankSquare(0, 8);
    int to = fileRankSquare(0, 9);
#elif defined(VARIANT_SIX)
    Board board = boardFromFen("5k/P5/6/6/6/2K3 w - - 0 1");
    int from = fileRankSquare(0, 4);
    int to = fileRankSquare(0, 5);
#else
    return;
#endif

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    int promotions = 0;
    for (int i = 0; i < count; i++)
        if (moves[i].from == from && moves[i].to == to) promotions++;

    TEST_ASSERT_EQUAL_INT(VARIANT.pawns.promotionTypeCount, promotions);
}

#if defined(VARIANT_SHAKO)

static void test_cannon_needs_screen(void) {
    /* Cannon c5, own pawn c7 as the screen, black pawn c9 as the target. */
    Board board = boardFromFen("9k/2p7/10/2P7/10/2C7/10/10/10/K9 w - - 0 1");
    Move move;

    /* c5 -> c6 is a quiet rook-like move. */
    TEST_ASSERT_TRUE(parseUciMove(&board, "c5c6", &move));

    /* c5 -> c9 captures over the c7 screen. */
    TEST_ASSERT_TRUE(parseUciMove(&board, "c5c9", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CAPTURE);

    /* c5 -> c8 is beyond the screen but empty: not a quiet move. */
    TEST_ASSERT_FALSE(parseUciMove(&board, "c5c8", &move));
}

static void test_elephant_jumps(void) {
    /* Elephant a1, own pawn b2 in the way, empty c3 behind it. */
    Board board = boardFromFen("9k/10/10/10/10/10/10/10/1P8/E2K6 w - - 0 1");
    Move move;

    TEST_ASSERT_TRUE(parseUciMove(&board, "a1c3", &move));
    TEST_ASSERT_FALSE(parseUciMove(&board, "a1b2", &move));
}

static void test_castling(void) {
    Board board = boardFromFen("9k/10/10/10/10/10/10/10/5K2R1/10 w KQ - 0 1");
    Move move;

    TEST_ASSERT_TRUE(parseUciMove(&board, "f2h2", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_CASTLE);

    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(PIECE_KING, boardPieceType(&after, fileRankSquare(7, 1)));
    TEST_ASSERT_EQUAL_INT(PIECE_ROOK, boardPieceType(&after, fileRankSquare(6, 1)));
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, boardPieceAt(&after, fileRankSquare(5, 1)));

    /* No rook on b2, so the queenside right cannot produce a move. */
    TEST_ASSERT_FALSE(parseUciMove(&board, "f2d2", &move));
}

static void test_en_passant(void) {
    Board board = boardFromFen("9k/10/10/10/10/3pP5/10/10/10/K9 w - d6 0 1");
    Move move;

    TEST_ASSERT_TRUE(parseUciMove(&board, "e5d6", &move));
    TEST_ASSERT_TRUE(move.flags & MOVE_ENPASSANT);

    Board after = board;
    makeMove(&after, &move);
    TEST_ASSERT_EQUAL_INT(SQUARE_EMPTY, boardPieceAt(&after, fileRankSquare(3, 4)));
    TEST_ASSERT_EQUAL_INT(PIECE_PAWN, boardPieceType(&after, fileRankSquare(3, 5)));
}

#endif /* VARIANT_SHAKO */

static void test_checkmate_and_stalemate(void) {
    Move moves[MAX_MOVES];

#if defined(VARIANT_SIX)
    Board mate = boardFromFen("kQ4/2K3/6/6/6/6 b - - 0 1");
    Board stalemate = boardFromFen("k5/2Q3/2K3/6/6/6 b - - 0 1");
#elif defined(VARIANT_SHAKO)
    Board mate = boardFromFen("kQ8/2K7/10/10/10/10/10/10/10/10 b - - 0 1");
    Board stalemate = boardFromFen("k9/2Q7/2K7/10/10/10/10/10/10/10 b - - 0 1");
#endif

    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&mate, moves, MAX_MOVES));
    TEST_ASSERT_TRUE(inCheck(&mate, BLACK));

    TEST_ASSERT_EQUAL_INT(0, generateLegalMoves(&stalemate, moves, MAX_MOVES));
    TEST_ASSERT_FALSE(inCheck(&stalemate, BLACK));
}

/* A color-and-rank mirror must produce the same perft: pawn directions,
 * castling sides, and en passant all have to be symmetric. */
static Board mirrorBoard(const Board *source) {
    Board mirror;
    boardClear(&mirror);

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = source->squares[sq];
        if (code == SQUARE_EMPTY) continue;

        int file = BOARD_FILES - 1 - squareFile(sq);
        int rank = BOARD_RANKS - 1 - squareRank(sq);
        int to = fileRankSquare(file, rank);
        mirror.squares[to] = (uint8_t)pieceCode(pieceCodeColor(code) ^ 1,
                                               pieceCodeType(code));
    }

    mirror.turn = (uint8_t)(source->turn ^ 1);
    mirror.castling = (uint8_t)(((source->castling & 0x3) << 2)
                              | ((source->castling & 0xC) >> 2));
    if (source->epSquare != SQ_NONE) {
        int file = BOARD_FILES - 1 - squareFile(source->epSquare);
        int rank = BOARD_RANKS - 1 - squareRank(source->epSquare);
        mirror.epSquare = (int8_t)fileRankSquare(file, rank);
    }
    mirror.halfmoves = source->halfmoves;
    mirror.fullmoves = source->fullmoves;

    boardRecompute(&mirror);
    return mirror;
}

static void test_mirror_perft(void) {
    Board board = boardStart();

    /* Use an asymmetric position so the check is meaningful: play the first
     * legal move, then mirror the result. */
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
    TEST_ASSERT_EQUAL_UINT64((uint64_t)EXPECTED_START_MOVES, perft(&board, 1));

#if defined(VARIANT_SIX)
    TEST_ASSERT_EQUAL_UINT64(244, perft(&board, 2));
    TEST_ASSERT_EQUAL_UINT64(4070, perft(&board, 3));
    TEST_ASSERT_EQUAL_UINT64(63468, perft(&board, 4));
#elif defined(VARIANT_SHAKO)
    TEST_ASSERT_EQUAL_UINT64(3422, perft(&board, 2));
    TEST_ASSERT_EQUAL_UINT64(189146, perft(&board, 3));
#endif
}

static void test_json_legal_moves(void) {
    char *json = engineLegalMoves("{\"position\":\"\"}");
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"moves\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"generatedBy\""));
    TEST_ASSERT_NOT_NULL(strstr(json, VARIANT.startFen));
    free(json);
}

static void test_json_apply_move(void) {
    Board board = boardStart();
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);
    TEST_ASSERT_TRUE(count > 0);

    char notation[16];
    moveToUci(&moves[0], notation, sizeof(notation));

    char request[512];
    snprintf(request, sizeof(request),
             "{\"position\":\"%s\",\"notation\":\"%s\"}",
             VARIANT.startFen, notation);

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

static void test_json_analyze(void) {
    char request[512];
    snprintf(request, sizeof(request),
             "{\"position\":\"%s\",\"depth\":1}", VARIANT.startFen);

    char *json = engineAnalyze(request);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"completedDepth\":1"));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"evaluationCentipawns\""));
    free(json);
}

int main(void) {
    engineInit();

    UNITY_BEGIN();
    RUN_TEST(test_bitboard_basics);
    RUN_TEST(test_start_fen_round_trip);
    RUN_TEST(test_start_position_pieces);
    RUN_TEST(test_start_legal_move_count);
    RUN_TEST(test_incremental_hash_matches_recompute);
    RUN_TEST(test_uci_round_trip);
    RUN_TEST(test_promotion_choices);
#if defined(VARIANT_SHAKO)
    RUN_TEST(test_cannon_needs_screen);
    RUN_TEST(test_elephant_jumps);
    RUN_TEST(test_castling);
    RUN_TEST(test_en_passant);
#endif
    RUN_TEST(test_checkmate_and_stalemate);
    RUN_TEST(test_mirror_perft);
    RUN_TEST(test_perft_start);
    RUN_TEST(test_json_legal_moves);
    RUN_TEST(test_json_apply_move);
    RUN_TEST(test_json_rejects_illegal_move);
    RUN_TEST(test_json_analyze);

    engineShutdown();
    return UNITY_END();
}
