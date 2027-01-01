extern char board[65];
extern int white_turn;

int own_piece(int sq);
int move_piece(int from, int to, char promo);
int needs_promotion(int from, int to);
int check_square(void);
int game_state(void);   // 0 playing, 1 checkmate, 2 stalemate
void new_game(void);