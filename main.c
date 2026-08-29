#include "types.h"

int main(void) {
    srand((unsigned int)time(NULL));

    BoardSquare board[TOTAL_SQUARES];
    Player      players[MAX_PLAYERS];
    GameState   state;

    /* order[t] holds the ID of the player taking the t-th turn.
       players[] itself is never reordered, so players[id] stays valid
       for every owner_id stored on the board. */
    int order[MAX_PLAYERS];

    board_init(board);
    player_init_all(players);
    state_init(&state);

    /* ---- Section 5: Before the Game Begins ---- */
    printf("MONOPOLY-LK Simulation\n\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        printf("Player %d : %s\n", i + 1, players[i].name);
    }
    printf("\nEach player begins with LKR %d.\n\n", INITIAL_CASH);

    /* ---- Section 5: Determining the First Player (Rule 2) ---- */
    order_determine(players, order);

    /* FIX: main used to call board_roll_dice() here and throw the result away. */

    state.current_round = 1;
    game_run(players, board, &state, order);

    return 0;
}