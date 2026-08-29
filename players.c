#include "types.h"

void player_init_all(Player players[]) {
    const char *names[] = {
        "Aggressive Investor", 
        "Conservative Banker",
        "Risk Taker", 
        "Opportunistic Trader"
    };
    AIStrategy strats[] = {
        STRATEGY_AGGRESSIVE, 
        STRATEGY_CONSERVATIVE,
        STRATEGY_RISK_TAKER, 
        STRATEGY_OPPORTUNISTIC
    };

    //Determine the number of players to initialize
    int table_size = (int)(sizeof(names) / sizeof(names[0]));
    int n;
    if (MAX_PLAYERS < table_size) {
        n = MAX_PLAYERS;
    } else {
        n = table_size;
    }

    for (int i = 0; i < n; i++) {
        players[i].id = i;
        snprintf(players[i].name, sizeof(players[i].name), "%s", names[i]);
        players[i].strategy = strats[i];

        players[i].cash = INITIAL_CASH; //30000
        players[i].position = 0;
        players[i].dice = 0;

        players[i].in_jail = false;
        players[i].jail_turns = 0;
        players[i].is_bankrupt = false;

        players[i].has_active_loan = false;
        players[i].loan_amount = 0;
        players[i].loan_rounds_remaining = 0;
        players[i].loan_interest_rate = 0;

        players[i].suffered_recent_loss = false;
    }
}

//Sort player order by dice roll
void order_sort_by_roll(Player players[], int order[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (players[order[j]].dice < players[order[j + 1]].dice) {
                int temp     = order[j];
                order[j]     = order[j + 1];
                order[j + 1] = temp;
            }
        }
    }
}

void order_reroll_tied(Player players[], int order[], int start, int end) {
    printf("\nTie detected. Re-rolling:\n");

    for (int i = start; i <= end; i++) {
        players[order[i]].dice = board_roll_dice();
        printf("%s re-rolls %d.\n", players[order[i]].name, players[order[i]].dice);
    }
}

void order_determine(Player players[], int order[]) {

    for (int i = 0; i < MAX_PLAYERS; i++) {
        order[i] = i;                       /* start in id order */
        players[i].dice = board_roll_dice();
        printf("%s rolls %d.\n", players[i].name, players[i].dice);
    }

    int tie_found;
    do {
        order_sort_by_roll(players, order, MAX_PLAYERS);

        tie_found = 0;
        int i = 0;
        while (i < MAX_PLAYERS - 1) {
            if (players[order[i]].dice == players[order[i + 1]].dice) {
                int end = i;
                while (end + 1 < MAX_PLAYERS && players[order[end]].dice == players[order[end + 1]].dice) {
                    end++;
                }
                order_reroll_tied(players, order, i, end);
                tie_found = 1;
                i = end + 1;
            } else {
                i++;
            }
        }
    }
    while (tie_found);
    printf("\n%s will begin the game.\n", players[order[0]].name);
    printf("\nTurn order:\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        printf("%s\n", players[order[i]].name);
    }
    printf("\n");
}