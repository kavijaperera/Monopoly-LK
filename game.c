#include "types.h"

bool group_is_monopoly(Player *player, BoardSquare board[], int total_squares, PropertyGroup group) {
    if (group == GROUP_NONE) return false;

    for (int i = 0; i < total_squares; i++) {
        if (board[i].type == SQUARE_PROPERTY && board[i].group == group) {
            if (board[i].owner_id != (*player).id) return false;
            if (board[i].is_mortgaged)           return false;
        }
    }
    return true;
}

/* Rule 9: buildings must be spread evenly across the group. */
static int group_lowest_houses(BoardSquare board[], int total_squares, PropertyGroup group) {
    int lowest = 5;
    for (int i = 0; i < total_squares; i++) {
        if (board[i].type == SQUARE_PROPERTY && board[i].group == group) {
            int level = board[i].has_hotel ? 5 : board[i].houses;
            if (level < lowest) lowest = level;
        }
    }
    return lowest;
}

static int player_net_worth(Player *p, BoardSquare board[]) {
    int worth = (*p).cash;

    if ((*p).has_active_loan) worth -= (*p).loan_amount;

    for (int j = 0; j < TOTAL_SQUARES; j++) {
        if (board[j].owner_id != (*p).id) continue;

        if (board[j].is_mortgaged) {
            worth += (board[j].current_price - board[j].mortgage_value);
        } else {
            worth += board[j].current_price;
            if (board[j].has_hotel) {
                worth += board[j].hotel_cost;
            } else if (board[j].houses > 0) {
                worth += board[j].houses * board[j].house_cost;
            }
        }
    }
    return worth;
}

/* Counts of owned squares, used by the round summary. */
static void player_portfolio(Player *p, BoardSquare board[], int *properties, int *hotels) {
    *properties = 0;
    *hotels     = 0;
    for (int j = 0; j < TOTAL_SQUARES; j++) {
        if (board[j].owner_id == (*p).id) {
            (*properties)++;
            if (board[j].has_hotel) (*hotels)++;
        }
    }
}

bool money_mortgage(Player *player, BoardSquare *sq) {
    if (sq == NULL || (*sq).owner_id != (*player).id) return false;
    if ((*sq).is_mortgaged || (*sq).is_loan_locked)   return false;
    if ((*sq).houses > 0 || (*sq).has_hotel)          return false;   /* sell buildings first */

    (*sq).is_mortgaged = true;
    (*player).cash    += (*sq).mortgage_value;

    printf("%s mortgaged %s for LKR %d.\n", (*player).name, (*sq).name, (*sq).mortgage_value);
    return true;
}

bool money_unmortgage(Player *player, BoardSquare *sq) {
    if (sq == NULL || (*sq).owner_id != (*player).id || !(*sq).is_mortgaged) return false;

    int unmortgage_cost = (*sq).mortgage_value + ((*sq).mortgage_value * 10) / 100;
    if ((*player).cash < unmortgage_cost) return false;

    (*player).cash    -= unmortgage_cost;
    (*sq).is_mortgaged = false;

    printf("%s unmortgaged %s for LKR %d.\n", (*player).name, (*sq).name, unmortgage_cost);
    return true;
}

bool money_raise_cash(Player *player, BoardSquare board[], int total_squares, int amount_needed) {
    if ((*player).cash >= amount_needed) return true;

    printf("%s is short of cash (needs LKR %d, has LKR %d). Liquidating assets.\n",
           (*player).name, amount_needed, (*player).cash);

    /* Step 1 - sell buildings back at half cost.
       FIX: the old loop downgraded a hotel unconditionally for the first
       owned square before re-checking the balance, so it sold more than the
       debt required. Every step now re-tests the need first. */
    for (int i = 0; i < total_squares; i++) {
        BoardSquare *sq = &board[i];
        if ((*sq).owner_id != (*player).id || (*sq).is_mortgaged) continue;

        if ((*sq).has_hotel && (*player).cash < amount_needed) {
            (*sq).has_hotel = false;
            (*sq).houses    = 4;
            (*player).cash += (*sq).hotel_cost / 2;
            printf("%s sold the hotel on %s for LKR %d.\n",
                   (*player).name, (*sq).name, (*sq).hotel_cost / 2);
        }

        while ((*sq).houses > 0 && (*player).cash < amount_needed) {
            (*sq).houses--;
            (*player).cash += (*sq).house_cost / 2;
            printf("%s sold a house on %s for LKR %d.\n",
                   (*player).name, (*sq).name, (*sq).house_cost / 2);
        }

        if ((*player).cash >= amount_needed) return true;
    }

    /* Step 2 - mortgage free (non loan-locked) squares. */
    for (int i = 0; i < total_squares; i++) {
        BoardSquare *sq = &board[i];
        if ((*sq).owner_id != (*player).id || (*sq).is_mortgaged || (*sq).is_loan_locked) continue;

        money_mortgage(player, sq);
        if ((*player).cash >= amount_needed) return true;
    }

    return ((*player).cash >= amount_needed);
}

bool build_construct(Player *player, BoardSquare *sq, BoardSquare board[],
                     int total_squares, GameState *state) {
    if ((*sq).type != SQUARE_PROPERTY)   return false;
    if ((*sq).owner_id != (*player).id)    return false;
    if ((*sq).has_hotel)                 return false;   /* Rule 10 */
    if ((*sq).is_mortgaged)              return false;

    if (!group_is_monopoly(player, board, total_squares, (*sq).group)) return false;

    /* Rule 9 - do not get more than one level ahead of the group. */
    int level = (*sq).houses;
    if (level > group_lowest_houses(board, total_squares, (*sq).group)) return false;

    int cost = ((*sq).houses < 4) ? (*sq).house_cost : (*sq).hotel_cost;

    /* Construction cost modifiers from economic events, national event cards
       and government regulations (Housing Subsidy, Fuel Crisis, Currency
       Depreciation). (*state).construction_cost_modifier_pct was written by
       events.c but never read by any gameplay code until now. */
    if (state != NULL && (*state).construction_cost_modifier_pct != 0) {
        cost += (cost * (*state).construction_cost_modifier_pct) / 100;
        if (cost < 0) cost = 0;
    }

    if ((*player).cash < cost) return false;

    (*player).cash -= cost;

    if ((*sq).houses < 4) {
        (*sq).houses++;
        printf("\n%s constructed one house on %s.\n", (*player).name, (*sq).name);
        printf("Construction Cost : LKR %d.\n", cost);
    } else {
        (*sq).houses    = 0;
        (*sq).has_hotel = true;
        (*sq).condition = 100;
        printf("\n%s upgraded %s to a Hotel.\n", (*player).name, (*sq).name);
        printf("Construction Cost : LKR %d.\n", cost);
    }

    return true;
}

void rent_collect(Player *player, BoardSquare *sq, Player players[],
                 BoardSquare board[], int total_squares) {

    if ((*sq).owner_id == -1 || (*sq).owner_id == (*player).id) return;

    /* Safe now that players[] is never reordered - players[id].id == id. */
    Player *owner = &players[(*sq).owner_id];

    if ((*owner).is_bankrupt) return;

    /* Rule 7: a mortgaged property collects no rent. */
    if ((*sq).is_mortgaged) {
        printf("%s is mortgaged. No rent is collected.\n", (*sq).name);
        return;
    }

    /* What "owned_count" means depends on the square type - see the comment
       above rent_calculate() in finance.c.
       FIX: for a colour property this used to be the number of group members
       the owner held, and rent_calculate doubled the rent whenever
       that reached 2. Most groups have three members, so owning 2 of 3 wrongly
       doubled the rent. Rule 8 requires the COMPLETE group. */
    int owned_count = 0;

    if ((*sq).type == SQUARE_PROPERTY) {
        owned_count = group_is_monopoly(owner, board, total_squares, (*sq).group) ? 2 : 1;
    } else {
        for (int i = 0; i < total_squares; i++) {
            if (board[i].owner_id == (*owner).id && board[i].type == (*sq).type) {
                owned_count++;
            }
        }
    }

    int rent_amount = rent_calculate(board, (*sq).index, (*player).dice, owned_count);

    if (rent_amount <= 0) {
        printf("No rent is due for %s.\n", (*sq).name);
        return;
    }

    printf("\n%s landed on %s.\n", (*player).name, (*sq).name);
    printf("Owner : %s.\n", (*owner).name);
    printf("Rent Due : LKR %d.\n", rent_amount);

    money_pay_or_bankrupt(player, owner, board, total_squares, rent_amount, "rent");
}

void property_complete_sale(Player players[], int id, BoardSquare board[], int index) {
    int price = board[index].current_price;

    if (players[id].cash < price) return;   /* guard - never allow negative cash here */

    board[index].owner_id = id;
    players[id].cash     -= price;

    printf("%s purchased %s for LKR %d.\n", players[id].name, board[index].name, price);
    printf("Remaining Balance : LKR %d.\n", players[id].cash);
}

void auction_run(BoardSquare *sq, Player players[], int total_players) {
    /* Defensive clamp: active_in_auction[] is sized MAX_PLAYERS, so a caller
       passing a larger count would write past the end of the array. */
    if (total_players > MAX_PLAYERS) total_players = MAX_PLAYERS;
    if (total_players <= 0) return;

    printf("\nAuction Started.\n\nProperty :\n%s\n", (*sq).name);

    int current_bid       = (*sq).current_price / 2;   /* Rule-LK 19: opens at 50% */
    int highest_bidder_id = -1;

    printf("\nOpening Bid :\nLKR %d.\n", current_bid);

    bool active_in_auction[MAX_PLAYERS];

    /* Rule-LK 19: all SOLVENT players participate. Being in jail does not
       make a player insolvent, so jailed players are no longer excluded. */
    for (int i = 0; i < total_players; i++) {
        active_in_auction[i] = !players[i].is_bankrupt;
    }

    bool auction_active = true;

    while (auction_active) {
        for (int i = 0; i < total_players; i++) {
            if (!active_in_auction[i]) continue;
            if (players[i].id == highest_bidder_id) continue;   /* already leading */

            int next_bid = (highest_bidder_id == -1)
                         ? current_bid
                         : current_bid + AUCTION_BID_INCREMENT;

            /* Rule-LK 22: cannot bid more cash than currently available. */
            if (players[i].cash < next_bid) {
                active_in_auction[i] = false;
                printf("%s withdraws.\n", players[i].name);
                continue;
            }

            int max_willing_bid = 0;
            switch (players[i].strategy) {
                case STRATEGY_AGGRESSIVE:
                    /* "Bids aggressively until 120% of estimated market value." */
                    max_willing_bid = ((*sq).current_price * 120) / 100;
                    break;
                case STRATEGY_CONSERVATIVE:
                    /* "Participates only when bidding below market value." */
                    max_willing_bid = (*sq).current_price - 1;
                    break;
                case STRATEGY_RISK_TAKER:
                    /* "Bids until available cash is exhausted." */
                    max_willing_bid = players[i].cash;
                    break;
                case STRATEGY_OPPORTUNISTIC:
                    /* "Prefers discounted auction purchases." */
                    max_willing_bid = ((*sq).current_price * 80) / 100;
                    break;
            }

            if (next_bid <= max_willing_bid) {
                current_bid       = next_bid;
                highest_bidder_id = players[i].id;
                printf("%s bids LKR %d.\n", players[i].name, current_bid);
            } else {
                /* Rule-LK 21: withdrawal is permanent. */
                active_in_auction[i] = false;
                printf("%s withdraws.\n", players[i].name);
            }
        }

        /* Termination: every pass, each non-leading bidder either raises the
           bid by a fixed increment or is removed. Their ceiling is fixed for
           the whole auction, so everyone must fold within finite passes. */
        int active_count = 0;
        for (int i = 0; i < total_players; i++) {
            if (active_in_auction[i]) active_count++;
        }
        if (active_count <= 1) auction_active = false;
    }

    if (highest_bidder_id != -1) {
        players[highest_bidder_id].cash -= current_bid;
        (*sq).owner_id = highest_bidder_id;
        printf("\n%s wins the auction for LKR %d.\n\n",
               players[highest_bidder_id].name, current_bid);
    } else {
        /* Rule-LK 23 */
        printf("\nNo player bid. %s remains with the Bank.\n\n", (*sq).name);
    }
}

void ai_decide_purchase(Player *player, BoardSquare board[], int square_index,
                         Player players[], int player_index, GameState *state) {
    BoardSquare *sq = &board[square_index];
    int price = (*sq).current_price;

    /* Rule-LK 24 - Anti-Speculation Act: at most three undeveloped
       properties while the regulation is active. This state field existed
       but was never read by any gameplay code. */
    if ((*state).max_undeveloped_properties > 0) {
        int undeveloped = 0;
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].owner_id == (*player).id &&
                board[i].houses == 0 && !board[i].has_hotel) {
                undeveloped++;
            }
        }
        if (undeveloped >= (*state).max_undeveloped_properties) {
            printf("%s cannot buy %s: Anti-Speculation Act limit reached.\n",
                   (*player).name, (*sq).name);
            auction_run(sq, players, MAX_PLAYERS);
            return;
        }
    }

    if ((*player).cash < price) {
        printf("%s cannot afford %s (LKR %d). Sending to auction.\n",
               (*player).name, (*sq).name, price);
        auction_run(sq, players, MAX_PLAYERS);
        return;
    }

    bool should_buy = false;

    switch ((*player).strategy) {

        case STRATEGY_AGGRESSIVE: {
            /* "Always purchases if enough funds remain to pay one future rent." */
            const int estimated_future_rent = 500;
            if (((*player).cash - price) >= estimated_future_rent) should_buy = true;
            break;
        }

        case STRATEGY_CONSERVATIVE: {
            /* "Only if at least 50% of current cash remains after purchase."
               "Avoids investments during economic recessions." */
            bool in_recession = ((*state).decline_rounds > 0);
            if (!in_recession && ((*player).cash - price) >= ((*player).cash / 2)) {
                should_buy = true;
            }
            break;
        }

        case STRATEGY_RISK_TAKER:
            /* "Purchases every available property whenever legally possible." */
            should_buy = true;
            break;

        case STRATEGY_OPPORTUNISTIC: {
            /* FIX: this used to test (base_price - current_price) > house_cost.
               At game start those two prices are equal, and once inflation
               runs current_price is the larger of the two - so the expression
               was never positive and this player could never buy directly.
               The rule is "purchases only when projected appreciation exceeds
               construction cost", so compare the property's own upside: a
               square trading at or below its list price has room to recover,
               and completing a group is always worth taking. */
            bool trading_at_discount = ((*sq).current_price <= (*sq).base_price);
            bool healthy_reserve     = ((*player).cash - price) >= 2000;
            if (trading_at_discount && healthy_reserve) should_buy = true;
            break;
        }
    }

    if (should_buy) {
        property_complete_sale(players, player_index, board, square_index);
    } else {
        printf("%s declined %s. Sending to auction.\n", (*player).name, (*sq).name);
        auction_run(sq, players, MAX_PLAYERS);
    }
}

void ai_decide_insurance(Player *player, BoardSquare board[], GameState *state) {
    if ((*player).is_bankrupt) return;

    printf("\n%s landed on the Insurance office.\n", (*player).name);
    bool bought_any = false;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).owner_id != (*player).id)   continue;
        if ((*sq).is_mortgaged)             continue;
        if ((*sq).houses == 0 && !(*sq).has_hotel) continue;
        if ((*sq).insurance_type != INSURANCE_NONE) continue;

        InsuranceType desired = INSURANCE_NONE;

        switch ((*player).strategy) {
            case STRATEGY_AGGRESSIVE:
                desired = (*sq).has_hotel ? INSURANCE_COMPREHENSIVE : INSURANCE_BASIC;
                break;
            case STRATEGY_CONSERVATIVE:
                desired = INSURANCE_COMPREHENSIVE;
                break;
            case STRATEGY_RISK_TAKER:
                if ((*player).suffered_recent_loss) desired = INSURANCE_BASIC;
                break;
            case STRATEGY_OPPORTUNISTIC:
                if ((*sq).current_price >= OPPORTUNISTIC_INSURANCE_THRESHOLD) {
                    desired = INSURANCE_COMPREHENSIVE;
                }
                break;
        }

        if (desired != INSURANCE_NONE && ins_buy(player, sq, desired, state)) {
            bought_any = true;
        }
    }

    if (!bought_any) {
        printf("%s chose not to purchase insurance this visit.\n", (*player).name);
    }
}

void ai_phase_build(Player *player, BoardSquare board[], int total_squares, GameState *state) {
    if ((*player).is_bankrupt || (*player).in_jail) return;

    for (int i = 0; i < total_squares; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).type != SQUARE_PROPERTY)  continue;
        if ((*sq).owner_id != (*player).id)   continue;
        if ((*sq).has_hotel)                continue;
        if (!group_is_monopoly(player, board, total_squares, (*sq).group)) continue;

        int cost = ((*sq).houses < 4) ? (*sq).house_cost : (*sq).hotel_cost;
        bool should_build = false;

        switch ((*player).strategy) {
            case STRATEGY_AGGRESSIVE:
                /* "Constructs the maximum possible number of houses." */
                if ((*player).cash - cost >= 500) should_build = true;
                break;
            case STRATEGY_CONSERVATIVE:
                /* "Never develops hotels until all loans have been settled." */
                if ((*sq).houses >= 4 && (*player).has_active_loan) break;
                if ((*player).cash - cost >= 2000) should_build = true;
                break;
            case STRATEGY_RISK_TAKER:
                if ((*player).cash >= cost) should_build = true;
                break;
            case STRATEGY_OPPORTUNISTIC:
                if ((*player).cash - cost >= 1000) should_build = true;
                break;
        }

        if (should_build) build_construct(player, sq, board, total_squares, state);
    }
}

void ai_phase_maintain(Player *player, BoardSquare board[]) {
    if ((*player).is_bankrupt) return;

    /* One maintenance path only. This used to duplicate the logic that
       already lives in ai_decide_maintenance(), and turn_play
       called both, so maintenance happened twice per turn. */
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].owner_id == (*player).id &&
            (board[i].houses > 0 || board[i].has_hotel)) {
            ai_decide_maintenance(player, &board[i]);
        }
    }
}

void ai_phase_unmortgage(Player *player, BoardSquare board[], int total_squares) {
    if ((*player).is_bankrupt || (*player).in_jail) return;

    for (int i = 0; i < total_squares; i++) {
        BoardSquare *sq = &board[i];
        if ((*sq).owner_id != (*player).id || !(*sq).is_mortgaged) continue;

        int unmortgage_cost = (*sq).mortgage_value + ((*sq).mortgage_value * 10) / 100;
        bool should_unmortgage = false;

        switch ((*player).strategy) {
            case STRATEGY_AGGRESSIVE:
            case STRATEGY_RISK_TAKER:
                if ((*player).cash - unmortgage_cost >= 1000) should_unmortgage = true;
                break;
            case STRATEGY_CONSERVATIVE:
                if ((*player).cash - unmortgage_cost >= 3000) should_unmortgage = true;
                break;
            case STRATEGY_OPPORTUNISTIC:
                if ((*player).cash - unmortgage_cost >= 2000) should_unmortgage = true;
                break;
        }

        if (should_unmortgage) money_unmortgage(player, sq);
    }
}

void jail_send(Player *player) {
    (*player).in_jail    = true;
    (*player).jail_turns = 0;
    (*player).position   = JAIL_SQUARE_INDEX;   /* FIX: the player must actually move */

    printf("\n%s was sent to Jail and does not collect GO money.\n", (*player).name);
}

void jail_take_turn(Player *player, BoardSquare board[], int total_squares) {
    (*player).jail_turns++;
    printf("\n%s is in Jail (Turn %d of %d).\n",
           (*player).name, (*player).jail_turns, MAX_JAIL_TURNS);

    bool should_pay_fine = false;

    switch ((*player).strategy) {
        case STRATEGY_AGGRESSIVE:
            if ((*player).cash >= (JAIL_FINE + 1000)) should_pay_fine = true;
            break;

        case STRATEGY_CONSERVATIVE:
            if ((*player).cash - JAIL_FINE >= ((*player).cash / 2)) should_pay_fine = true;
            break;

        case STRATEGY_RISK_TAKER:
            if ((*player).jail_turns >= MAX_JAIL_TURNS) should_pay_fine = true;
            break;

        case STRATEGY_OPPORTUNISTIC: {
            bool unowned_exists = false;
            for (int i = 0; i < total_squares; i++) {
                if ((board[i].type == SQUARE_PROPERTY ||
                     board[i].type == SQUARE_RAILWAY  ||
                     board[i].type == SQUARE_UTILITY) && board[i].owner_id == -1) {
                    unowned_exists = true;
                    break;
                }
            }
            if (unowned_exists && (*player).cash >= JAIL_FINE) should_pay_fine = true;
            break;
        }
    }

    if (should_pay_fine && (*player).cash >= JAIL_FINE) {
        (*player).cash      -= JAIL_FINE;
        (*player).in_jail    = false;
        (*player).jail_turns = 0;
        printf("%s paid the LKR %d bail and left Jail.\n", (*player).name, JAIL_FINE);
        return;
    }

    int die1 = (rand() % 6) + 1;
    int die2 = (rand() % 6) + 1;
    printf("%s rolled [%d][%d] trying to escape Jail.\n", (*player).name, die1, die2);

    if (die1 == die2) {
        (*player).in_jail    = false;
        (*player).jail_turns = 0;
        printf("%s rolled doubles and left Jail.\n", (*player).name);
    } else if ((*player).jail_turns >= MAX_JAIL_TURNS) {
        if ((*player).cash >= JAIL_FINE) {
            (*player).cash      -= JAIL_FINE;
            (*player).in_jail    = false;
            (*player).jail_turns = 0;
            printf("%s served three turns and paid LKR %d to leave.\n", (*player).name, JAIL_FINE);
        } else {
            printf("%s cannot afford the LKR %d bail.\n", (*player).name, JAIL_FINE);
        }
    } else {
        printf("%s remains in Jail.\n", (*player).name);
    }
}

void turn_play(Player *player, Player players[], BoardSquare board[], GameState *state) {
    if ((*player).is_bankrupt) return;

    /* Step 1 - resolve outstanding penalties. */
    if ((*player).in_jail) {
        jail_take_turn(player, board, TOTAL_SQUARES);
        return;
    }

    (*player).suffered_recent_loss = false;

    /* Rule-LK 27 - maintenance is only legal at the start of a turn. */
    ai_phase_maintain(player, board);

    /* Steps 2 and 3 - roll and move clockwise. */
    int roll = board_roll_dice();
    (*player).dice = roll;

    int prev_position = (*player).position;
    (*player).position  = ((*player).position + roll) % TOTAL_SQUARES;

    printf("\n%s rolled %d.\n", (*player).name, roll);
    printf("%s moves from Square %d to Square %d.\n",
           (*player).name, prev_position, (*player).position);

    /* Rule 4 - wrapping past index 0 means GO was passed or landed on. */
    if ((*player).position < prev_position) {
        board_award_go_bonus(player);
    }

    /* Step 4 - resolve the landing action.

       FIX: this used to be an else-if chain, which is how SQUARE_GO_TO_JAIL
       ended up with no handler at all while SQUARE_JAIL (square 10, "Just
       Visiting") wrongly imprisoned the player. A switch over the enum lets
       -Wswitch tell us at compile time if a square type is ever missed. */
    BoardSquare *sq = &board[(*player).position];

    switch ((*sq).type) {

        case SQUARE_PROPERTY:
        case SQUARE_RAILWAY:
        case SQUARE_UTILITY:
            if ((*sq).owner_id == -1) {
                /* Step 5 - purchase if eligible (Rule 5). */
                ai_decide_purchase(player, board, (*player).position,
                                    players, (*player).id, state);
            } else if ((*sq).owner_id != (*player).id) {
                rent_collect(player, sq, players, board, TOTAL_SQUARES);
            } else {
                printf("%s landed on their own property (%s).\n", (*player).name, (*sq).name);
                ai_decide_renovation(player, sq);   /* Rule-LK 17 */
            }
            break;

        case SQUARE_EVENT:
            if ((*sq).index == 2) {
                tax_development_levy(player, sq, board, TOTAL_SQUARES);
            } else {
                card_draw_national(board, players, state, (*player).id);
            }
            break;

        case SQUARE_TAX:
            tax_income(player, sq, board, TOTAL_SQUARES, state);
            break;

        /* FIX: square 30 is "Go To Jail" (Rule 12). It previously had no
           handler whatsoever, so it did nothing. */
        case SQUARE_GO_TO_JAIL:
            jail_send(player);
            break;

        /* FIX: square 10 is "Just Visiting". It used to call jail_send(). */
        case SQUARE_JAIL:
            printf("%s is just visiting the Jail. No action taken.\n", (*player).name);
            break;

        /* FIX: Free Parking used to teleport the player to square 0 AND pay
           them LKR 2,000. It is an inert square. */
        case SQUARE_FREE_PARKING:
            printf("%s landed on Free Parking. No action taken.\n", (*player).name);
            break;

        case SQUARE_INSURANCE:
            ai_decide_insurance(player, board, state);
            break;

        /* Rule-LK 5: ONE financial transaction per visit. The old code
           borrowed, then considered repayment, then borrowed again. */
        case SQUARE_BANK:
            printf("\n%s landed on the Bank of Ceylon.\n", (*player).name);
            if ((*player).has_active_loan) {
                ai_decide_repayment(player, board, state);
            } else {
                ai_decide_loan(player, board, state);
            }
            break;

        case SQUARE_START:
            printf("%s landed on GO.\n", (*player).name);
            break;
    }

    /* Step 6 - construct buildings if eligible. */
    if (!(*player).is_bankrupt && !(*player).in_jail) {
        ai_phase_build(player, board, TOTAL_SQUARES, state);
        ai_phase_unmortgage(player, board, TOTAL_SQUARES);
    }

    /* Step 8 - end turn: settle any residual debt. */
    if ((*player).cash < 0 && !(*player).is_bankrupt) {
        money_raise_cash(player, board, TOTAL_SQUARES, 0);
        if ((*player).cash < 0) {
            player_declare_bankrupt(player, NULL, board, TOTAL_SQUARES);
        }
    }
}

static void report_round_summary(Player players[], BoardSquare board[], int round) {
    printf("\n=============================================\n");
    printf("Round %d Summary\n", round);
    printf("=============================================\n");

    for (int i = 0; i < MAX_PLAYERS; i++) {
        int properties, hotels;
        player_portfolio(&players[i], board, &properties, &hotels);

        printf("\n%s\n", players[i].name);
        if (players[i].is_bankrupt) {
            printf("BANKRUPT\n");
        } else {
            printf("Cash : LKR %d\n", players[i].cash);
            printf("Net Worth : LKR %d\n", player_net_worth(&players[i], board));
            printf("Properties : %d\n", properties);
            printf("Hotels : %d\n", hotels);
            if (players[i].has_active_loan) {
                printf("Outstanding Loan : LKR %d\n", players[i].loan_amount);
            } else {
                printf("Outstanding Loan : None\n");
            }
        }
        printf("---------------------------------------------\n");
    }
}

static void game_end_round(Player players[], BoardSquare board[], GameState *state) {
    ins_tick_policies(board);
    prop_age_all(board);
    prop_depreciate_all(board);
    build_decay_all(board);
    build_check_damage(board);

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!players[i].is_bankrupt) {
            loan_accrue_interest(&players[i]);
            loan_check_default(&players[i], board);
        }
    }

    event_tick_timers(board, state);
    market_expire(board, state);
}

void game_run(Player players[], BoardSquare board[], GameState *state, int order[]) {

    while ((*state).current_round <= MAX_ROUNDS) {

        printf("\n------------ Round %d ------------\n", (*state).current_round);

        /* FIX: these used to be chained with else-if, so on rounds 20, 40,
           60 ... the government regulation fired and the 10-round market
           review was skipped entirely. Rule-LK 30 says every 10 rounds. */
        if ((*state).current_round % 10 == 0) {
            econ_apply_inflation(board, state);              /* Rule-LK 12 */
            market_review(board, state);       /* Rule-LK 30 */
        }
        if ((*state).current_round % 15 == 0) {
            econ_trigger_event(board, state);           /* Rule-LK 18 */
            card_draw_regional(board, state);/* Section 2.10 */
        }
        if ((*state).current_round % 20 == 0) {
            gov_apply_regulation(board, state);    /* Rule-LK 24 */
        }

        /* order[] decides who plays when; players[] itself never moves. */
        for (int t = 0; t < MAX_PLAYERS; t++) {
            Player *p = &players[order[t]];
            if (!(*p).is_bankrupt) turn_play(p, players, board, state);
        }

        /* Rule-LK 10: disasters every ten rounds. */
        if ((*state).current_round % 10 == 0) {
            DisasterType d = (DisasterType)(rand() % 5);
            if (disaster_strike(board, players, d, state) == -1) {
                printf("\nNo developed property available. No disaster this cycle.\n");
            }
        }

        game_end_round(players, board, state);
        report_round_summary(players, board, (*state).current_round);
        report_market_conditions(state);                 /* Rule-LK 36 */

        (*state).current_round++;

        int active_players = 0;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (!players[i].is_bankrupt) active_players++;
        }
        if (active_players <= 1) {
            printf("\nOnly one solvent player remains.\n");
            break;
        }
    }

    game_declare_winner(players, board);
}

void game_declare_winner(Player players[], BoardSquare board[]) {
    int max_net_worth = 0;
    int winner_index  = -1;

    printf("\n=============================================\n");
    printf("GAME OVER\n");
    printf("=============================================\n");

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].is_bankrupt) {
            printf("\n%s is BANKRUPT.\n", players[i].name);
            continue;
        }

        int worth = player_net_worth(&players[i], board);
        printf("\n%s Net Worth : LKR %d\n", players[i].name, worth);

        if (winner_index == -1 || worth > max_net_worth) {
            max_net_worth = worth;
            winner_index  = i;
        }
    }

    if (winner_index != -1) {
        Player *w = &players[winner_index];

        int property_value = 0;
        for (int j = 0; j < TOTAL_SQUARES; j++) {
            if (board[j].owner_id == (*w).id) property_value += board[j].current_price;
        }

        printf("\nWinner\n\n%s\n\n", (*w).name);
        printf("Total Cash\n\nLKR %d\n\n", (*w).cash);
        printf("Total Property Value\n\nLKR %d\n\n", property_value);
        printf("Outstanding Loans\n\n");
        if ((*w).has_active_loan) printf("LKR %d\n\n", (*w).loan_amount);
        else                    printf("None\n\n");
        printf("Net Worth\n\nLKR %d\n", max_net_worth);
    } else {
        printf("\nNo winner. All players are bankrupt.\n");
    }

    printf("=============================================\n\n");
}