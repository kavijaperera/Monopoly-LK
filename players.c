#include "types.h"

void player_init_all(Player players[]) {
    const char *names[] = {
        "Aggressive Investor", "Conservative Banker",
        "Risk Taker", "Opportunistic Trader"
    };
    AIStrategy strats[] = {
        STRATEGY_AGGRESSIVE, STRATEGY_CONSERVATIVE,
        STRATEGY_RISK_TAKER, STRATEGY_OPPORTUNISTIC
    };

    /* FIX (out of bounds): names[] and strats[] hold exactly 4 entries.
       If MAX_PLAYERS is ever raised the old loop would read past both
       arrays. Clamp to whichever is smaller. */
    int table_size = (int)(sizeof(names) / sizeof(names[0]));
    int n = (MAX_PLAYERS < table_size) ? MAX_PLAYERS : table_size;

    for (int i = 0; i < n; i++) {
        players[i].id = i;
        snprintf(players[i].name, sizeof(players[i].name), "%s", names[i]);
        players[i].strategy = strats[i];

        players[i].cash     = INITIAL_CASH;   /* Rule 1: LKR 30,000 */
        players[i].position = 0;
        players[i].dice     = 0;

        players[i].in_jail     = false;
        players[i].jail_turns  = 0;
        players[i].is_bankrupt = false;

        players[i].has_active_loan       = false;
        players[i].loan_amount           = 0;
        players[i].loan_rounds_remaining = 0;
        players[i].loan_interest_rate    = 0;

        players[i].suffered_recent_loss = false;
    }
}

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

/* Rule 2: everyone rolls two dice, highest total goes first,
   tied players re-roll until the order is settled. */
void order_determine(Player players[], int order[]) {

    for (int i = 0; i < MAX_PLAYERS; i++) {
        order[i] = i;                       /* start in id order */
        players[i].dice = board_roll_dice();
        printf("%s rolls %d.\n", players[i].name, players[i].dice);
    }

    /* Re-sort the WHOLE array, then scan for adjacent ties. Because the
       sort happens at the top of every pass, a re-roll can never leave
       the array unsorted and can never hide a tie in non-adjacent slots.
       The loop ends on the first clean pass. It terminates with
       probability 1 (each re-roll is independent), though it is not
       bounded by a fixed number of iterations. */
    int tie_found;
    do {
        order_sort_by_roll(players, order, MAX_PLAYERS);

        tie_found = 0;
        int i = 0;
        while (i < MAX_PLAYERS - 1) {
            if (players[order[i]].dice == players[order[i + 1]].dice) {

                /* widen to cover the whole run of equal values */
                int end = i;
                while (end + 1 < MAX_PLAYERS &&
                       players[order[end]].dice == players[order[end + 1]].dice) {
                    end++;
                }

                order_reroll_tied(players, order, i, end);
                tie_found = 1;
                i = end + 1;
            } else {
                i++;
            }
        }
    } while (tie_found);

    printf("\n%s will begin the game.\n", players[order[0]].name);

    printf("\nTurn order:\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        printf("%s\n", players[order[i]].name);
    }
    printf("\n");
}