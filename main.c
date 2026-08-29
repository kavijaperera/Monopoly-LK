#include "types.h"

int main(void) {
    srand((unsigned int)time(NULL));

    BoardSquare board[TOTAL_SQUARES];
    Player players[MAX_PLAYERS];
    GameState state;
    //Stores turn sequencing//
    int order[MAX_PLAYERS];

    board_init(board);
    player_init_all(players);
    state_init(&state);

    printf("MONOPOLY-LK Simulation\n\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        printf("Player %d : %s\n", i + 1, players[i].name);
    }
    printf("\nEach player begins with LKR %d.\n\n", INITIAL_CASH);

    //Determining the First Player//
    order_determine(players, order);
    state.current_round = 1;
    game_run(players, board, &state, order);

    return 0;
}