#include "types.h"

static bool fin_is_collateral(BoardSquare *sq);
static void prop_clear_buildings(BoardSquare *sq);
static void ins_clear(BoardSquare *sq);

static bool fin_is_collateral(BoardSquare *sq) {
    return ((*sq).type == SQUARE_PROPERTY ||
            (*sq).type == SQUARE_RAILWAY  ||
            (*sq).type == SQUARE_UTILITY);
}

bool money_pay_or_bankrupt(Player *payer, Player *creditor, BoardSquare board[],
                     int total_squares, int amount, const char *reason) {
    if (amount <= 0) return true;

    if ((*payer).cash < amount) {
        money_raise_cash(payer, board, total_squares, amount);
    }

    if ((*payer).cash >= amount) {
        (*payer).cash -= amount;
        if (creditor != NULL) (*creditor).cash += amount;
        (*payer).suffered_recent_loss = true;

        printf("%s paid LKR %d (%s).\n", (*payer).name, amount, reason);
        printf("%s remaining cash balance : LKR %d\n", (*payer).name, (*payer).cash);
        return true;
    }

    printf("%s cannot afford LKR %d (%s)!\n", (*payer).name, amount, reason);
    player_declare_bankrupt(payer, creditor, board, total_squares);
    return false;
}

/* Rule 14: bankruptcy. */
void player_declare_bankrupt(Player *player, Player *creditor, BoardSquare board[], int total_squares) {
    if ((*player).is_bankrupt) return;   /* never process twice */

    (*player).is_bankrupt = true;
    (*player).in_jail     = false;
    (*player).jail_turns  = 0;

    (*player).has_active_loan       = false;
    (*player).loan_amount           = 0;
    (*player).loan_rounds_remaining = 0;
    (*player).loan_interest_rate    = 0;

    /* Cash first, so the creditor is paid before the balance is zeroed. */
    if (creditor != NULL && (*player).cash > 0) {
        printf("LKR %d cash transferred to %s.\n", (*player).cash, (*creditor).name);
        (*creditor).cash += (*player).cash;
    }
    (*player).cash = 0;

    for (int i = 0; i < total_squares; i++) {
        if (board[i].owner_id == (*player).id) {
            prop_clear_buildings(&board[i]);
            ins_clear(&board[i]);

            board[i].owner_id       = -1;
            board[i].is_mortgaged   = false;
            board[i].is_loan_locked = false;
            board[i].condition      = 100;
            board[i].property_age   = 0;
            board[i].is_closed      = false;
            board[i].closed_rounds  = 0;

            printf("%s surrendered to the Bank and is available again.\n", board[i].name);
        }
    }

    printf("\n%s has been declared bankrupt.\n", (*player).name);
    printf("Remaining assets transferred to the Bank.\n\n");
}

/* Rule-LK 2: 75% of the mortgage value of all free collateral. */
int loan_max_amount(Player *player, BoardSquare board[]) {
    int total_mortgage_value = 0;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].owner_id == (*player).id &&
            fin_is_collateral(&board[i]) &&
            !board[i].is_loan_locked &&
            !board[i].is_mortgaged) {
            total_mortgage_value += board[i].mortgage_value;
        }
    }
    return (total_mortgage_value * LOAN_MAX_PCT) / 100;
}

bool loan_take(Player *player, BoardSquare board[], GameState *state, int requested_amount) {
    if ((*player).has_active_loan) {
        printf("%s already has an active loan and cannot obtain another.\n", (*player).name);
        return false;
    }

    int max_loan = loan_max_amount(player, board);
    if (requested_amount <= 0 || requested_amount > max_loan) {
        printf("%s cannot borrow LKR %d (max eligible loan is LKR %d).\n",
               (*player).name, requested_amount, max_loan);
        return false;
    }

    int pledged_value = 0;
    printf("%s obtained a secured loan.\n\n", (*player).name);
    printf("Loan Amount : LKR %d\n\nCollateral :\n", requested_amount);

    /* Pledge squares until 75% of the pledged mortgage value covers the loan. */
    for (int i = 0; i < TOTAL_SQUARES &&
                    (pledged_value * LOAN_MAX_PCT) / 100 < requested_amount; i++) {
        if (board[i].owner_id == (*player).id &&
            fin_is_collateral(&board[i]) &&
            !board[i].is_loan_locked &&
            !board[i].is_mortgaged) {
            board[i].is_loan_locked = true;
            pledged_value += board[i].mortgage_value;
            printf("%s\n", board[i].name);
        }
    }

    (*player).has_active_loan       = true;
    (*player).loan_amount           = requested_amount;
    (*player).loan_rounds_remaining = LOAN_DEFAULT_ROUNDS;
    (*player).loan_interest_rate    = (*state).current_base_interest;
    (*player).cash                 += requested_amount;

    printf("\nInterest Rate : %d%%\nDuration : %d Rounds\n",
           (*player).loan_interest_rate, LOAN_DEFAULT_ROUNDS);
    return true;
}

void loan_repay(Player *player, BoardSquare board[], int amount) {
    if (!(*player).has_active_loan) {
        printf("%s does not have an active loan to repay.\n", (*player).name);
        return;
    }
    if (amount > (*player).cash)        amount = (*player).cash;
    if (amount > (*player).loan_amount) amount = (*player).loan_amount;
    if (amount <= 0) return;

    (*player).cash        -= amount;
    (*player).loan_amount -= amount;

    printf("%s repaid LKR %d.\n\nOutstanding Balance :\nLKR %d.\n",
           (*player).name, amount, (*player).loan_amount);

    if ((*player).loan_amount == 0) {
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].owner_id == (*player).id && board[i].is_loan_locked) {
                board[i].is_loan_locked = false;
            }
        }
        (*player).has_active_loan       = false;
        (*player).loan_rounds_remaining = 0;
        (*player).loan_interest_rate    = 0;
        printf("Loan fully settled. All collateral released.\n");
    }
}

/* Rule-LK 4: interest compounds at the end of every complete round. */
void loan_accrue_interest(Player *player) {
    if (!(*player).has_active_loan) return;

    int interest = ((*player).loan_amount * (*player).loan_interest_rate) / 100;
    (*player).loan_amount += interest;
    (*player).loan_rounds_remaining--;
}

/* Rule-LK 6 / 7: failure to repay within the duration causes default. */
void loan_check_default(Player *player, BoardSquare board[]) {
    if (!(*player).has_active_loan || (*player).loan_rounds_remaining > 0) return;

    printf("%s has defaulted.\n\nCollateral has been foreclosed.\n\nOutstanding debt cleared.\n",
           (*player).name);

    bool any_assets_left = false;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].owner_id == (*player).id) {
            if (board[i].is_loan_locked) {
                board[i].owner_id       = -1;
                board[i].is_loan_locked = false;
                board[i].is_mortgaged   = false;
                prop_clear_buildings(&board[i]);
                ins_clear(&board[i]);
            } else {
                any_assets_left = true;
            }
        }
    }

    (*player).has_active_loan       = false;
    (*player).loan_amount           = 0;
    (*player).loan_rounds_remaining = 0;
    (*player).loan_interest_rate    = 0;

    if (!any_assets_left && (*player).cash <= 0) {
        player_declare_bankrupt(player, NULL, board, TOTAL_SQUARES);
    }
}

//income tax//
void tax_income(Player *player, BoardSquare *sq, BoardSquare board[],
                int total_squares, GameState *state) {
    int tax_amount = (state != NULL) ? (*state).income_tax_amount : 1000;

    printf("\n%s landed on %s.\n", (*player).name, (*sq).name);
    printf("Government Tax Due : LKR %d\n", tax_amount);

    money_pay_or_bankrupt(player, NULL, board, total_squares, tax_amount, "Income Tax");
}

void tax_development_levy(Player *player, BoardSquare *sq,
                                       BoardSquare board[], int total_squares) {
    printf("\n%s landed on %s.\n", (*player).name, (*sq).name);

    long total_property_value = 0;
    for (int i = 0; i < total_squares; i++) {
        if (board[i].owner_id == (*player).id) {
            total_property_value += board[i].current_price;
        }
    }

    int levy = (int)((total_property_value * 10) / 100);

    if (levy <= 0) {
        printf("%s owns no property. No levy due.\n", (*player).name);
        return;
    }

    printf("Community Development Fund Levy : 10%% of LKR %ld = LKR %d\n",
           total_property_value, levy);

    money_pay_or_bankrupt(player, NULL, board, total_squares, levy,
                    "Community Development Fund");
}

//Property and Building//

static void prop_clear_buildings(BoardSquare *sq) {
    (*sq).houses    = 0;
    (*sq).has_hotel = false;
    (*sq).condition = 100;
    (*sq).structural_damage        = false;
    (*sq).rounds_since_maintenance = 0;
}

static void ins_clear(BoardSquare *sq) {
    (*sq).insurance_type             = INSURANCE_NONE;
    (*sq).insurance_rounds_remaining = 0;
    (*sq).insurance_reminder_sent    = false;
}

void prop_age_all(BoardSquare board[]) {
    if (board == NULL) return;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].owner_id != -1) board[i].property_age++;
    }
}

void prop_depreciate_all(BoardSquare board[]) {
    if (board == NULL) return;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).owner_id == -1) continue;
        if ((*sq).property_age <= DEPRECIATION_AGE_START) continue;
        if (((*sq).property_age - DEPRECIATION_AGE_START) % DEPRECIATION_INTERVAL != 0) continue;

        int step_loss = ((*sq).base_price * DEPRECIATION_STEP_PCT) / 100;
        int min_allowed_price = (*sq).base_price - ((*sq).base_price * DEPRECIATION_MAX_PCT) / 100;

        if ((*sq).structural_damage) {
            min_allowed_price -= ((*sq).base_price * STRUCTURAL_VALUE_LOSS_PCT) / 100;
        }
        if (min_allowed_price < 0) min_allowed_price = 0;

        if ((*sq).current_price > min_allowed_price) {
            (*sq).current_price -= step_loss;
            if ((*sq).current_price < min_allowed_price) {
                (*sq).current_price = min_allowed_price;
            }

            printf("Property %s has depreciated by %d%%.\n", (*sq).name, DEPRECIATION_STEP_PCT);
            printf("Current Value : LKR %d.\n", (*sq).current_price);
        }
    }
}

/* Rule-LK 17: the owner may renovate on landing. */
int prop_renovate(Player *player, BoardSquare *prop) {
    if (player == NULL || prop == NULL) return -1;
    if ((*prop).owner_id != (*player).id)   return -1;

    if ((*prop).is_mortgaged) {
        printf("Cannot renovate %s while it is mortgaged.\n", (*prop).name);
        return -1;
    }
    if ((*prop).property_age <= DEPRECIATION_AGE_START) {
        return -1;   /* not old enough - stay quiet, this runs every landing */
    }

    int cost = ((*prop).current_price * RENOVATION_COST_PCT) / 100;
    if (cost > (*player).cash) {
        printf("%s cannot afford to renovate %s (needs LKR %d).\n",
               (*player).name, (*prop).name, cost);
        return -1;
    }

    (*player).cash      -= cost;
    (*prop).property_age = 0;

    if ((*prop).structural_damage) {
        (*prop).current_price = (*prop).base_price -
                              ((*prop).base_price * STRUCTURAL_VALUE_LOSS_PCT) / 100;
        printf("%s renovated %s for LKR %d. Age reset (structural damage still active).\n",
               (*player).name, (*prop).name, cost);
    } else {
        (*prop).current_price = (*prop).base_price;
        printf("%s renovated %s for LKR %d. Value restored to LKR %d.\n",
               (*player).name, (*prop).name, cost, (*prop).current_price);
    }

    return cost;
}

void build_decay_all(BoardSquare board[]) {
    if (board == NULL) return;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).houses == 0 && !(*sq).has_hotel) continue;
        if ((*sq).is_mortgaged) continue;

        (*sq).condition -= CONDITION_DECAY_PER_ROUND;
        if ((*sq).condition < 0) (*sq).condition = 0;

        (*sq).rounds_since_maintenance++;
    }
}

/* Rule-LK 27: maintenance only at the beginning of the owner's turn. */
bool build_maintain(Player *player, BoardSquare *prop) {
    if (player == NULL || prop == NULL) return false;
    if ((*prop).owner_id != (*player).id)   return false;
    if ((*prop).houses == 0 && !(*prop).has_hotel) return false;
    if ((*prop).condition >= 100) return false;   /* nothing to restore */

    if ((*prop).is_mortgaged) return false;

    int cost;
    if ((*prop).has_hotel) {
        cost = ((*prop).hotel_cost * HOTEL_MAINTENANCE_PCT) / 100;
    } else {
        cost = ((*prop).house_cost * HOUSE_MAINTENANCE_PCT * (*prop).houses) / 100;
    }

    if ((*prop).structural_damage) {
        cost += (cost * STRUCTURAL_MAINT_INCREASE_PCT) / 100;
    }

    if (cost > (*player).cash) return false;

    (*player).cash  -= cost;
    (*prop).condition = 100;
    (*prop).rounds_since_maintenance = 0;

    printf("%s performed maintenance on %s for LKR %d.\n",
           (*player).name, (*prop).name, cost);
    return true;
}

/* Rule-LK 28: neglect past 20 rounds causes structural damage. */
void build_check_damage(BoardSquare board[]) {
    if (board == NULL) return;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).structural_damage) continue;
        if ((*sq).houses == 0 && !(*sq).has_hotel) continue;
        if ((*sq).rounds_since_maintenance <= MAINTENANCE_NEGLECT_LIMIT) continue;

        (*sq).current_price -= ((*sq).current_price * STRUCTURAL_VALUE_LOSS_PCT) / 100;
        (*sq).base_rent     -= ((*sq).base_rent     * STRUCTURAL_RENT_LOSS_PCT)  / 100;
        (*sq).structural_damage = true;

        printf("Structural damage occurred on %s.\n", (*sq).name);
    }
}

/* Rule-LK 29: repair structural damage for 25% of replacement value. */
int build_repair_damage(Player *player, BoardSquare *prop) {
    if (player == NULL || prop == NULL) return -1;
    if ((*prop).owner_id != (*player).id || !(*prop).structural_damage) return -1;

    if ((*prop).is_mortgaged) {
        printf("Cannot renovate %s while it is mortgaged.\n", (*prop).name);
        return -1;
    }

    int replacement_value = (*prop).has_hotel
                          ? (*prop).hotel_cost
                          : ((*prop).house_cost * (*prop).houses);
    int cost = (replacement_value * DAMAGED_RENOVATION_PCT) / 100;

    if (cost > (*player).cash) return -1;

    (*player).cash -= cost;

    (*prop).current_price = (*prop).base_price;
    /* exact inverse of the -25% applied in build_check_damage */
    (*prop).base_rent = ((*prop).base_rent * 100) / (100 - STRUCTURAL_RENT_LOSS_PCT);

    (*prop).condition = 100;
    (*prop).structural_damage = false;
    (*prop).rounds_since_maintenance = 0;

    printf("%s repaired structural damage on %s for LKR %d.\n",
           (*player).name, (*prop).name, cost);
    return cost;
}

int ins_premium(BoardSquare *prop, InsuranceType type, GameState *state) {
    int pct = 0;
    switch (type) {
        case INSURANCE_BASIC:         pct = (*state).basic_premium_pct;         break;
        case INSURANCE_COMPREHENSIVE: pct = (*state).comprehensive_premium_pct; break;
        case INSURANCE_BUSINESS:      pct = (*state).business_premium_pct;      break;
        default: return 0;
    }
    return ((*prop).current_price * pct) / 100;
}

bool ins_buy(Player *player, BoardSquare *prop, InsuranceType type, GameState *state) {
    if (type == INSURANCE_NONE) {
        printf("Invalid insurance selection.\n");
        return false;
    }
    if ((*prop).owner_id != (*player).id) {
        printf("%s does not own %s and cannot insure it.\n", (*player).name, (*prop).name);
        return false;
    }
    if ((*prop).is_mortgaged) {
        printf("Cannot purchase insurance for %s because it is mortgaged.\n", (*prop).name);
        return false;
    }
    if (type == INSURANCE_BUSINESS && !(*prop).has_hotel) {
        printf("Business Interruption Insurance only applies to properties with a hotel.\n");
        return false;
    }

    int premium = ins_premium(prop, type, state);
    if (premium > (*player).cash) {
        printf("%s cannot afford the LKR %d premium for %s.\n",
               (*player).name, premium, (*prop).name);
        return false;
    }

    (*player).cash -= premium;
    (*prop).insurance_type             = type;
    (*prop).insurance_rounds_remaining = INSURANCE_DURATION;
    (*prop).insurance_reminder_sent    = false;

    const char *label;
    switch (type) {
        case INSURANCE_BASIC:         label = "Basic Property Insurance";      break;
        case INSURANCE_COMPREHENSIVE: label = "Comprehensive Insurance";       break;
        case INSURANCE_BUSINESS:      label = "Business Interruption Insurance"; break;
        default:                      label = "Unknown Insurance";            break;
    }

    printf("%s purchased.\n\nProperty : %s\n\nPremium : LKR %d.\n",
           label, (*prop).name, premium);
    return true;
}

/* Rule-LK 9: 20-round policies, reminder 3 rounds before expiry. */
void ins_tick_policies(BoardSquare board[]) {
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).insurance_type == INSURANCE_NONE) continue;

        (*sq).insurance_rounds_remaining--;

        if ((*sq).insurance_rounds_remaining == INSURANCE_WARNING_AT &&
            !(*sq).insurance_reminder_sent) {
            printf("Insurance policy on %s expires in %d rounds.\n",
                   (*sq).name, INSURANCE_WARNING_AT);
            (*sq).insurance_reminder_sent = true;
        }

        if ((*sq).insurance_rounds_remaining <= 0) {
            printf("Insurance policy on %s has expired.\n", (*sq).name);
            ins_clear(sq);
        }
    }
}

/* Rule-LK 10: a disaster hits one randomly selected developed property. */
int disaster_strike(BoardSquare board[], Player players[], DisasterType disaster, GameState *state) {
    int candidates[TOTAL_SQUARES];
    int count = 0;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].owner_id != -1 && (board[i].houses > 0 || board[i].has_hotel)) {
            candidates[count++] = i;
        }
    }
    if (count == 0) return -1;

    int idx = candidates[rand() % count];
    BoardSquare *sq = &board[idx];
    Player *owner = &players[(*sq).owner_id];   /* valid now that players[] never moves */

    const char *disaster_name;
    switch (disaster) {
        case DISASTER_FIRE:              disaster_name = "Fire";              break;
        case DISASTER_FLOOD:             disaster_name = "Flood";             break;
        case DISASTER_RIOT:              disaster_name = "Riot";              break;
        case DISASTER_BUILDING_COLLAPSE: disaster_name = "Building Collapse"; break;
        default:                         disaster_name = "Electrical Failure";break;
    }

    int repair_cost = ((*sq).current_price * (*state).repair_cost_pct) / 100;

    printf("\n%s occurred.\n\nAffected Property :\n\n%s.\n\n", disaster_name, (*sq).name);

    if ((*sq).insurance_type != INSURANCE_NONE) {
        int comp_pct = BASIC_COMPENSATION_PCT;
        if ((*sq).insurance_type == INSURANCE_COMPREHENSIVE) {
            comp_pct = COMPREHENSIVE_COMPENSATION_PCT;
        } else if ((*sq).insurance_type == INSURANCE_BUSINESS && (*sq).has_hotel) {
            comp_pct = BUSINESS_COMPENSATION_PCT;
        }

        int compensation = (repair_cost * comp_pct) / 100;
        (*owner).cash += compensation;

        if ((*owner).cash >= repair_cost) {
            (*owner).cash -= repair_cost;
            (*sq).condition = 100;
            printf("Insurance Claim Approved.\n\nCompensation Paid :\nLKR %d.\nProperty repaired.\n",
                   compensation);
        } else {
            (*sq).condition = 0;   /* Rule-LK 11: closed until repaired */
            printf("Insurance Claim Approved (LKR %d), but %s lacks the funds to complete repairs.\n",
                   compensation, (*owner).name);
        }
    } else {
        printf("No active insurance. Repair cost of LKR %d is owed by %s.\n",
               repair_cost, (*owner).name);
        if ((*owner).cash >= repair_cost) {
            (*owner).cash -= repair_cost;
            (*sq).condition = 100;
            printf("Repairs paid in full.\n");
        } else {
            (*sq).condition = 0;
            printf("%s cannot afford repairs (LKR %d). Building is closed.\n",
                   (*owner).name, repair_cost);
        }
    }

    (*owner).suffered_recent_loss = true;
    return idx;
}

//Rent and AI decision//

/* Table 6 - rent multiplier indexed by house count (0..4). */
static const int RENT_MULTIPLIER[5] = {1, 2, 3, 5, 7};

/* Table 7 - railway rent indexed by stations owned (1..4). */
static const int RAILWAY_RENT[5] = {0, 250, 500, 1000, 2000};

/* Table 3 - condition to rent percentage. */
int rent_condition_factor(int condition) {
    if (condition >= 90) return 100;
    if (condition >= 75) return 90;
    if (condition >= 50) return 75;
    if (condition >= 25) return 50;
    return 0;   /* Building Closed */
}

int rent_calculate(BoardSquare board[], int square_index, int dice_roll, int owned_count) {

    if (board == NULL || square_index < 0 || square_index >= TOTAL_SQUARES) return 0;

    BoardSquare *sq = &board[square_index];

    /* FIX (Rule-LK 3): loan-locked collateral "continues earning rent",
       so is_loan_locked is NOT a reason to collect zero. */
    if ((*sq).owner_id == -1 || (*sq).is_mortgaged || (*sq).is_closed) return 0;

    switch ((*sq).type) {

        case SQUARE_RAILWAY: {
            if (owned_count <= 0) return 0;
            int count = owned_count;
            if (count < 1) count = 1;
            if (count > 4) count = 4;      /* keeps RAILWAY_RENT[] in range */
            return RAILWAY_RENT[count];
        }

        case SQUARE_UTILITY: {
            if (owned_count <= 0) return 0;
            /* FIX (Table 8): rent is 4x or 10x the DICE VALUE. The old code
               multiplied by a further 100, making utility rent 100x too big. */
            int multiplier = (owned_count >= 2) ? 10 : 4;
            return multiplier * dice_roll;
        }

        case SQUARE_PROPERTY: {
            /* Defensive clamp. build_construct() guarantees houses is 0..4,
               but clamping means a future change cannot turn this into an
               out-of-bounds read of RENT_MULTIPLIER[]. */
            int houses = (*sq).houses;
            if (houses < 0) houses = 0;
            if (houses > 4) houses = 4;

            int rent;
            if ((*sq).has_hotel) {
                rent = (*sq).base_rent * HOTEL_RENT_MULTIPLIER;
            } else if (houses > 0) {
                rent = (*sq).base_rent * RENT_MULTIPLIER[houses];
            } else {
                rent = (*sq).base_rent;
                /* Rule 8: undeveloped rent doubles only on a full monopoly. */
                if (owned_count >= 2) rent *= 2;
            }

            /* Table 3: condition scales the rent, 0% means Building Closed. */
            int pct = (*sq).has_hotel || houses > 0
                    ? rent_condition_factor((*sq).condition)
                    : 100;                       /* bare land does not decay */

            return (rent * pct) / 100;
        }

        default:
            return 0;
    }
}

void ai_decide_loan(Player *player, BoardSquare board[], GameState *state) {
    if ((*player).is_bankrupt || (*player).has_active_loan) return;

    int max_loan = loan_max_amount(player, board);
    if (max_loan <= 0) return;

    int requested_amount = 0;

    switch ((*player).strategy) {
        case STRATEGY_AGGRESSIVE:
            requested_amount = max_loan;
            printf("%s (Aggressive) requests the maximum loan of LKR %d.\n",
                   (*player).name, requested_amount);
            break;

        case STRATEGY_CONSERVATIVE:
            /* "Avoids obtaining loans unless bankruptcy is imminent." */
            if ((*player).cash < 2000) {
                requested_amount = max_loan / 2;
                printf("%s (Conservative) requests an emergency loan of LKR %d.\n",
                       (*player).name, requested_amount);
            }
            break;

        case STRATEGY_RISK_TAKER:
            /* "Always borrows the maximum loan permitted." */
            requested_amount = max_loan;
            printf("%s (Risk Taker) requests full loan leverage of LKR %d.\n",
                   (*player).name, requested_amount);
            break;

        case STRATEGY_OPPORTUNISTIC:
            /* "Obtains loans only when projected return exceeds borrowing cost." */
            if ((*state).current_base_interest <= 8) {
                requested_amount = (max_loan * 75) / 100;
                printf("%s (Opportunistic) borrows LKR %d at a favourable rate.\n",
                       (*player).name, requested_amount);
            }
            break;
    }

    /* FIX: loan_take() used to be called twice here, so every bank visit
       printed a spurious "already has an active loan" line. */
    if (requested_amount > 0) {
        loan_take(player, board, state, requested_amount);
    }
}

void ai_decide_repayment(Player *player, BoardSquare board[], GameState *state) {
    (void)state;
    if (!(*player).has_active_loan) return;

    int repay_amount = 0;

    switch ((*player).strategy) {
        case STRATEGY_CONSERVATIVE:
            if ((*player).cash >= (*player).loan_amount) {
                repay_amount = (*player).loan_amount;
            } else if ((*player).cash > 1000) {
                repay_amount = (*player).cash - 1000;
            }
            break;

        case STRATEGY_AGGRESSIVE:
            if ((*player).cash >= 2 * (*player).loan_amount) {
                repay_amount = (*player).loan_amount;
            }
            break;

        case STRATEGY_OPPORTUNISTIC:
            if ((*player).cash > ((*player).loan_amount * 3) / 2) {
                repay_amount = (*player).loan_amount / 2;
            }
            break;

        case STRATEGY_RISK_TAKER:
            break;   /* prefers leverage - never repays voluntarily */
    }

    if (repay_amount > 0) {
        loan_repay(player, board, repay_amount);
    }
}

void ai_decide_maintenance(Player *player, BoardSquare *prop) {
    if ((*player).is_bankrupt || (*prop).owner_id != (*player).id) return;
    if ((*prop).houses == 0 && !(*prop).has_hotel) return;

    bool should_maintain = false;

    switch ((*player).strategy) {
        case STRATEGY_AGGRESSIVE:
            if ((*prop).condition < 90) should_maintain = true;
            break;
        case STRATEGY_CONSERVATIVE:
            if ((*prop).condition < 70 && (*player).cash > 3000) should_maintain = true;
            break;
        case STRATEGY_RISK_TAKER:
            /* "Ignores property depreciation until repair becomes unavoidable." */
            if ((*prop).condition < 40) should_maintain = true;
            break;
        case STRATEGY_OPPORTUNISTIC:
            if ((*prop).condition < 60) should_maintain = true;
            break;
    }

    if (should_maintain) build_maintain(player, prop);
}

void ai_decide_renovation(Player *player, BoardSquare *prop) {
    if (player == NULL || prop == NULL || (*player).is_bankrupt) return;
    if ((*prop).owner_id != (*player).id) return;

    /* 1. Structural damage first - it caps rent hardest. */
    if ((*prop).structural_damage) {
        bool repair = false;
        switch ((*player).strategy) {
            case STRATEGY_AGGRESSIVE:    repair = true;                    break;
            case STRATEGY_CONSERVATIVE:  repair = ((*player).cash > 1500);   break;
            case STRATEGY_RISK_TAKER:    repair = ((*player).cash > 500);    break;
            case STRATEGY_OPPORTUNISTIC: repair = ((*player).cash > 1000);   break;
        }
        if (repair) build_repair_damage(player, prop);
    }

    /* 2. Age renovation (Rule-LK 17). */
    if ((*prop).property_age > DEPRECIATION_AGE_START) {
        bool renovate = false;
        switch ((*player).strategy) {
            case STRATEGY_AGGRESSIVE:
            case STRATEGY_OPPORTUNISTIC:
                renovate = true;
                break;
            case STRATEGY_CONSERVATIVE:
                renovate = ((*player).cash > 2500);
                break;
            case STRATEGY_RISK_TAKER:
                renovate = ((*prop).property_age > DEPRECIATION_AGE_START + 5 &&
                            (*player).cash > 1000);
                break;
        }
        if (renovate) prop_renovate(player, prop);
    }
}