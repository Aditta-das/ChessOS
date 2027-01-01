#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "chess.h"

#define START "rnbqkbnr" "pppppppp" "........" "........" \
              "........" "........" "PPPPPPPP" "RNBQKBNR"

char board[65] = START;
int white_turn = 1;
static char touched[64];
static int ep = -1;
static int quiet = 0;           // half-moves since a capture or pawn move
static char history[101][70];   // positions seen since then

void new_game(void) {
    strcpy(board, START);
    memset(touched, 0, sizeof touched);
    white_turn = 1;
    ep = -1;
    quiet = 0;
}

int own_piece(int sq) {
    return white_turn ? isupper(board[sq]) : islower(board[sq]);
}

static int pawn_ok(int from, int to) {
    int white = isupper(board[from]);
    int dir = white ? -1 : 1;
    int start = white ? 6 : 1;
    int dr = to / 8 - from / 8;
    int dc = to % 8 - from % 8;

    if (dc == 0 && board[to] == '.') {
        if (dr == dir) return 1;
        if (dr == 2 * dir && from / 8 == start &&
            board[from + 8 * dir] == '.') return 1;
    }
    return abs(dc) == 1 && dr == dir && (board[to] != '.' || to == ep);
}

static int path_clear(int from, int to) {
    int dr = to / 8 - from / 8;
    int dc = to % 8 - from % 8;
    int step = 8 * ((dr > 0) - (dr < 0)) + ((dc > 0) - (dc < 0));
    for (int sq = from + step; sq != to; sq += step)
        if (board[sq] != '.') return 0;
    return 1;
}

static int can_move(int from, int to) {
    int dr = abs(to / 8 - from / 8);
    int dc = abs(to % 8 - from % 8);
    int straight = (dr == 0 || dc == 0);
    int diagonal = (dr == dc);

    switch (tolower(board[from])) {
    case 'p': return pawn_ok(from, to);
    case 'n': return dr * dc == 2;
    case 'k': return dr <= 1 && dc <= 1;
    case 'r': return straight && path_clear(from, to);
    case 'b': return diagonal && path_clear(from, to);
    case 'q': return (straight || diagonal) && path_clear(from, to);
    }
    return 0;
}

int check_square(void) {
    int king = -1;
    for (int i = 0; i < 64; i++)
        if (board[i] == (white_turn ? 'K' : 'k')) king = i;
    if (king < 0) return -1;

    for (int i = 0; i < 64; i++) {
        int enemy = white_turn ? islower(board[i]) : isupper(board[i]);
        if (enemy && can_move(i, king)) return king;
    }
    return -1;
}

static int castle_ok(int from, int to) {
    int home = white_turn ? 60 : 4;
    char king = white_turn ? 'K' : 'k';
    char rook = white_turn ? 'R' : 'r';
    if (from != home || board[home] != king || touched[home]) return 0;
    if (to != home + 2 && to != home - 2) return 0;

    int corner = to > from ? home + 3 : home - 4;
    if (board[corner] != rook || touched[corner]) return 0;
    if (!path_clear(home, corner) || check_square() >= 0) return 0;

    int step = to > from ? 1 : -1;
    for (int sq = from + step; sq != to + step; sq += step) {
        board[sq] = king;
        board[home] = '.';
        int safe = check_square() < 0;
        board[sq] = '.';
        board[home] = king;
        if (!safe) return 0;
    }
    return 1;
}

static int ep_victim(int from, int to) {
    if (tolower(board[from]) != 'p' || to != ep) return -1;
    return from / 8 * 8 + to % 8;
}

static int legal(int from, int to) {
    if (!own_piece(from) || own_piece(to)) return 0;
    if (castle_ok(from, to)) return 1;
    if (!can_move(from, to)) return 0;

    int victim = ep_victim(from, to);
    char moved = board[from], taken = board[to];
    char pawn = victim >= 0 ? board[victim] : '.';
    board[to] = moved;
    board[from] = '.';
    if (victim >= 0) board[victim] = '.';

    int safe = check_square() < 0;

    board[from] = moved;
    board[to] = taken;
    if (victim >= 0) board[victim] = pawn;
    return safe;
}

// remember the position: pieces, turn, castling and en passant
static void save_position(void) {
    static const int corners[4] = {0, 7, 56, 63};
    char *key = history[quiet];
    memcpy(key, board, 64);
    key[64] = white_turn;
    for (int i = 0; i < 4; i++) {
        int home = corners[i] < 8 ? 4 : 60;
        key[65 + i] = !touched[home] && !touched[corners[i]];
    }
    key[69] = 64;                       // no en passant
    for (int from = 0; ep >= 0 && from < 64; from++)
        if (tolower(board[from]) == 'p' && legal(from, ep)) key[69] = ep;
}

static int threefold(void) {
    int same = 0;
    for (int i = 0; i < quiet; i++)
        if (memcmp(history[i], history[quiet], 70) == 0) same++;
    return same >= 2;
}

// only kings, one knight or bishop, or bishops on one color
static int not_enough(void) {
    int knights = 0, light = 0, dark = 0;
    for (int i = 0; i < 64; i++) {
        char p = tolower(board[i]);
        if (p == 'p' || p == 'r' || p == 'q') return 0;
        if (p == 'n') knights++;
        if (p == 'b') {
            if ((i / 8 + i % 8) % 2) dark++;
            else light++;
        }
    }
    if (knights) return knights == 1 && light + dark == 0;
    return light == 0 || dark == 0;
}

int game_state(void) {
    for (int from = 0; from < 64; from++)
        for (int to = 0; to < 64; to++)
            if (legal(from, to))
                return (quiet >= 100 || threefold() || not_enough()) ? 2 : 0;
    return check_square() >= 0 ? 1 : 2;
}

int needs_promotion(int from, int to) {
    return game_state() == 0 && tolower(board[from]) == 'p' &&
           (to / 8 == 0 || to / 8 == 7) && legal(from, to);
}

int move_piece(int from, int to, char promo) {
    if (game_state() != 0 || !legal(from, to)) return 0;
    if (quiet == 0) save_position();
    char p = tolower(board[from]);
    int capture = board[to] != '.';

    int victim = ep_victim(from, to);
    if (victim >= 0) board[victim] = '.';

    if (p == 'k' && abs(to - from) == 2) {
        int corner = to > from ? from + 3 : from - 4;
        board[(from + to) / 2] = board[corner];
        board[corner] = '.';
    }
    board[to] = board[from];
    board[from] = '.';
    if (p == 'p' && (to / 8 == 0 || to / 8 == 7))
        board[to] = white_turn ? toupper(promo) : promo;
    touched[from] = touched[to] = 1;

    ep = (p == 'p' && abs(to - from) == 16) ? (from + to) / 2 : -1;
    white_turn = !white_turn;
    quiet = (p == 'p' || capture) ? 0 : quiet + 1;
    save_position();
    return 1;
}