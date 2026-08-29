#include "types.h"

#define SOUTHERN_GROUP GROUP_YELLOW

#define ECONOMIC_EVENT_ROUNDS  15
#define GOV_REGULATION_ROUNDS  20
#define REGIONAL_CARD_ROUNDS   15
#define MARKET_REVIEW_ROUNDS   10
#define NATIONAL_CARD_COUNT    20
#define GROUP_COOLDOWN_ROUNDS  30

/* Table 9 gives the legal interest band: 5% in an Economic Boom up to
   15% in an Economic Recession. Nothing in the code enforced the top of
   that band. current_base_interest had a floor (< 1) but no ceiling, and
   five separate code paths push it upward against only two that pull it
   down, so it compounded from 8% to nearly 60% over a 500-round game. */
#define INTEREST_MIN 5
#define INTEREST_MAX 15

static void set_base_interest(GameState *state, int value) {
    if (value < INTEREST_MIN) value = INTEREST_MIN;
    if (value > INTEREST_MAX) value = INTEREST_MAX;
    (*state).current_base_interest = value;
}

static const int INFLATION_RATES[] = {-3, 0, 2, 5, 8, 12};
#define INFLATION_RATE_COUNT (int)(sizeof(INFLATION_RATES) / sizeof(INFLATION_RATES[0]))

static const char *ECONOMIC_EVENT_NAMES[] = {
    "Tourism Boom", "Fuel Crisis", "Heavy Monsoon", "Economic Recession",
    "Stock Market Boom", "Government Housing Programme", "Foreign Investment",
    "Political Unrest"
};

static const char *GOV_REGULATION_NAMES[] = {
    "Increase Property Tax", "Reduce Loan Interest", "Housing Subsidy",
    "Luxury Property Tax", "Railway Modernization", "Electricity Tariff Revision",
    "Insurance Regulation", "Anti-Speculation Act"
};

static const char *NATIONAL_CARD_NAMES[NATIONAL_CARD_COUNT] = {
    "Tourism Hype", "Fuel Shortage", "Heavy Floods", "Political Rally",
    "Stock Market Rise", "Economic Downturn", "Housing Subsidy",
    "Interest Rate Cut", "Interest Rate Increase", "Tax Amnesty",
    "Power Failure", "Foreign Funding", "Port Expansion", "Festival Season",
    "Labour Strike", "Insurance Discount", "Property Revaluation",
    "Currency Depreciation", "Government Grant", "National Disaster"
};

static const RegionalCard REGIONAL_CARDS[] = {
    {"Southern Tourism Boom",         "Galle Fort, Unawatuna and Hikkaduwa rental income +40%",  {GROUP_YELLOW,    GROUP_NONE, GROUP_NONE}, -1,  40},
    {"Port City Expansion",           "Pettah, Maradana and Colombo Fort Station values +25%",   {GROUP_BROWN,     GROUP_NONE, GROUP_NONE}, -1,  25},
    {"IT Industry Growth",            "Maharagama, Nugegoda and Kottawa values +20%",            {GROUP_PINK,      GROUP_NONE, GROUP_NONE}, -1,  20},
    {"Northern Development Programme","Jaffna Town, Nallur and Trincomalee values +30%",         {GROUP_GREEN,     GROUP_NONE, GROUP_NONE}, -1,  30},
    {"Tea Export Boom",               "Nuwara Eliya value +35%",                                {GROUP_DARK_BLUE, GROUP_NONE, GROUP_NONE}, 37,  35},
    {"Airport Expansion",             "Negombo, Katunayake and Ja-Ela rents +30%",               {GROUP_ORANGE,    GROUP_NONE, GROUP_NONE}, -1,  30},
    {"University City Growth",        "Peradeniya and Kandy City values +20%",                   {GROUP_RED,       GROUP_NONE, GROUP_NONE}, -1,  20},
    {"Beach Pollution",               "Southern coastal rents -30%",                             {GROUP_YELLOW,    GROUP_NONE, GROUP_NONE}, -1, -30},
    {"Flood Damage",                  "Low-lying coastal properties lose 20% value",             {GROUP_YELLOW,    GROUP_NONE, GROUP_NONE}, -1, -20},
    {"Transport Strike",              "Railway revenue reduced by 40%",                          {GROUP_NONE,      GROUP_NONE, GROUP_NONE}, -1, -40},
    {"Electricity Tariff Increase",   "Utility rent +25%",                                       {GROUP_NONE,      GROUP_NONE, GROUP_NONE}, -1,  25},
    {"Water Shortage",                "Water utility revenue +20%; surrounding properties -10%", {GROUP_NONE,      GROUP_NONE, GROUP_NONE}, -1,  20}
};

#define REGIONAL_CARD_COUNT (int)(sizeof(REGIONAL_CARDS) / sizeof(REGIONAL_CARDS[0]))

/* Rule-LK 14: New Value = Previous Value x (1 + rate). */
static int pct_apply(int value, int pct) {
    int v = value + (value * pct) / 100;
    return (v < 0) ? 0 : v;
}

static int pct_revert(int value, int pct) {
    int denom = 100 + pct;
    if (denom == 0) return value;         /* guard against divide-by-zero */
    int v = value - (value * pct) / denom;
    return (v < 0) ? 0 : v;
}

static int pct_nudge(int value, int rate) {
    int delta = (value * rate) / 100;
    if (rate > 0 && delta <= 0) delta =  1;
    if (rate < 0 && delta >= 0) delta = -1;

    value += delta;
    if (value < 1) value = 1;
    return value;
}

static void group_scale_value(BoardSquare board[], PropertyGroup group, int pct, bool reverse) {
    if (group == GROUP_NONE) return;
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].group == group) {
            board[i].current_price = reverse ? pct_revert(board[i].current_price, pct)
                                             : pct_apply  (board[i].current_price, pct);
        }
    }
}

static void group_scale_rent(BoardSquare board[], PropertyGroup group, int pct, bool reverse) {
    if (group == GROUP_NONE) return;
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].group == group) {
            board[i].base_rent = reverse ? pct_revert(board[i].base_rent, pct)
                                         : pct_apply  (board[i].base_rent, pct);
        }
    }
}

static void type_scale_rent(BoardSquare board[], SquareType type, int pct, bool reverse) {
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].type == type) {
            board[i].base_rent = reverse ? pct_revert(board[i].base_rent, pct)
                                         : pct_apply  (board[i].base_rent, pct);
        }
    }
}

static void type_scale_value(BoardSquare board[], SquareType type, int pct, bool reverse) {
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].type == type) {
            board[i].current_price = reverse ? pct_revert(board[i].current_price, pct)
                                             : pct_apply  (board[i].current_price, pct);
        }
    }
}

void state_init(GameState *state) {
    (*state).current_round         = 0;
    (*state).active_inflation_rate = 0;
    (*state).current_base_interest = 8;   /* within the 5-15 band */   /* Table 9 - Stable Economy */

    (*state).boom_group    = GROUP_NONE;
    (*state).boom_rounds   = 0;
    (*state).decline_group = GROUP_NONE;
    (*state).decline_rounds = 0;

    (*state).active_regional_card = -1;
    (*state).regional_rounds      = 0;

    (*state).active_national_event = -1;
    (*state).national_event_rounds = 0;
    (*state).event_affected_player = -1;

    (*state).active_economic_event           = -1;
    (*state).economic_event_rounds_remaining = 0;

    (*state).active_gov_regulation           = -1;
    (*state).gov_regulation_rounds_remaining = 0;

    (*state).national_card_deck_index = 0;

    (*state).income_tax_amount             = 1000;
    (*state).hotel_rent_bonus_pct          = 0;
    (*state).hotel_rent_bonus_rounds       = 0;
    (*state).railway_rent_bonus_pct        = 0;
    (*state).railway_rent_bonus_rounds     = 0;
    (*state).utility_rent_bonus_pct        = 0;
    (*state).utility_rent_bonus_rounds     = 0;
    (*state).construction_cost_modifier_pct = 0;
    (*state).max_undeveloped_properties     = -1;

    (*state).basic_premium_pct         = BASIC_PREMIUM_PCT;
    (*state).comprehensive_premium_pct = COMPREHENSIVE_PREMIUM_PCT;
    (*state).business_premium_pct      = BUSINESS_PREMIUM_PCT;
    (*state).repair_cost_pct           = REPAIR_COST_PCT;

    for (int g = 0; g < GROUP_COUNT; g++) {
        (*state).group_last_boom_round[g]    = -GROUP_COOLDOWN_ROUNDS;
        (*state).group_last_decline_round[g] = -GROUP_COOLDOWN_ROUNDS;
    }
}

/* Bounds note: g runs GROUP_BROWN(1)..GROUP_DARK_BLUE(8), i.e. 8 values,
   and count only grows inside that loop, so count <= 8 always. */
static PropertyGroup market_pick_group(GameState *state, int exclude_group, int *last_round_table) {
    PropertyGroup candidates[GROUP_COUNT];
    int count = 0;

    for (int g = GROUP_BROWN; g <= GROUP_DARK_BLUE; g++) {
        if (g == exclude_group) continue;
        /* Rule-LK 33: 30-round cooldown before a group repeats. */
        if ((*state).current_round - last_round_table[g] < GROUP_COOLDOWN_ROUNDS) continue;
        candidates[count++] = (PropertyGroup)g;
    }

    if (count == 0) return GROUP_NONE;
    return candidates[rand() % count];
}

void market_review(BoardSquare board[], GameState *state) {
    /* Only start a new review once the previous one has expired. */
    if ((*state).boom_group != GROUP_NONE || (*state).decline_group != GROUP_NONE) return;

    PropertyGroup boom    = market_pick_group(state, (*state).decline_group, (*state).group_last_boom_round);
    PropertyGroup decline = market_pick_group(state, boom, (*state).group_last_decline_round);

    if (boom != GROUP_NONE) {
        /* Rule-LK 31 */
        group_scale_value(board, boom, 20, false);
        group_scale_rent (board, boom, 25, false);
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].group == boom) {
                board[i].house_cost     = pct_apply(board[i].house_cost, 10);
                board[i].hotel_cost     = pct_apply(board[i].hotel_cost, 10);
                board[i].mortgage_value = pct_apply(board[i].mortgage_value, 15);
            }
        }
        (*state).boom_group  = boom;
        (*state).boom_rounds = MARKET_REVIEW_ROUNDS;
        (*state).group_last_boom_round[boom] = (*state).current_round;
    }

    if (decline != GROUP_NONE) {
        /* Rule-LK 32 */
        group_scale_value(board, decline, -15, false);
        group_scale_rent (board, decline, -20, false);
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].group == decline) {
                board[i].mortgage_value = pct_apply(board[i].mortgage_value, -10);
            }
        }
        (*state).decline_group  = decline;
        (*state).decline_rounds = MARKET_REVIEW_ROUNDS;
        (*state).group_last_decline_round[decline] = (*state).current_round;
    }

    printf("\nProperty Market Reviewed.\n");
    printf("Market Boom    : %s (%d rounds)\n", board_group_label(boom), MARKET_REVIEW_ROUNDS);
    printf("Market Decline : %s (%d rounds)\n", board_group_label(decline), MARKET_REVIEW_ROUNDS);
}

void market_expire(BoardSquare board[], GameState *state) {

    if ((*state).boom_group != GROUP_NONE && (*state).boom_rounds <= 0) {
        PropertyGroup g = (*state).boom_group;

        group_scale_value(board, g, 20, true);
        group_scale_rent (board, g, 25, true);
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].group == g) {
                board[i].house_cost     = pct_revert(board[i].house_cost, 10);
                board[i].hotel_cost     = pct_revert(board[i].hotel_cost, 10);
                board[i].mortgage_value = pct_revert(board[i].mortgage_value, 15);
            }
        }
        printf("Market Boom on the %s group has ended.\n", board_group_label(g));
        (*state).boom_group = GROUP_NONE;
    }

    if ((*state).decline_group != GROUP_NONE && (*state).decline_rounds <= 0) {
        PropertyGroup g = (*state).decline_group;

        group_scale_value(board, g, -15, true);
        group_scale_rent (board, g, -20, true);
        for (int i = 0; i < TOTAL_SQUARES; i++) {
            if (board[i].group == g) {
                board[i].mortgage_value = pct_revert(board[i].mortgage_value, -10);
            }
        }
        printf("Market Decline on the %s group has ended.\n", board_group_label(g));
        (*state).decline_group = GROUP_NONE;
    }
}

/* One helper per card, driven by the card table. Every card now applies
   and reverts through pct_apply/pct_revert, so all twelve are symmetric. */
static void card_apply_regional(BoardSquare board[], int idx, bool reverse) {
    switch (idx) {
        case 0:  group_scale_rent (board, GROUP_YELLOW,     40, reverse); break;
        case 1:  group_scale_value(board, GROUP_BROWN,      25, reverse);
                 board[5].current_price = reverse ? pct_revert(board[5].current_price, 25)
                                                  : pct_apply  (board[5].current_price, 25);
                 break;
        case 2:  group_scale_value(board, GROUP_PINK,       20, reverse); break;
        case 3:  group_scale_value(board, GROUP_GREEN,      30, reverse); break;
        case 4:  board[37].current_price = reverse ? pct_revert(board[37].current_price, 35)
                                                   : pct_apply  (board[37].current_price, 35);
                 break;
        case 5:  group_scale_rent (board, GROUP_ORANGE,     30, reverse); break;
        case 6:  group_scale_value(board, GROUP_RED,        20, reverse); break;
        case 7:  group_scale_rent (board, GROUP_YELLOW,    -30, reverse); break;
        case 8:  group_scale_value(board, GROUP_YELLOW,    -20, reverse); break;
        case 9:  type_scale_rent  (board, SQUARE_RAILWAY,  -40, reverse); break;
        case 10: type_scale_rent  (board, SQUARE_UTILITY,   25, reverse); break;
        case 11: type_scale_rent  (board, SQUARE_UTILITY,   20, reverse);
                 /* surrounding properties -10% */
                 for (int i = 0; i < TOTAL_SQUARES; i++) {
                     if (board[i].type != SQUARE_UTILITY) continue;
                     if (i > 0 && board[i-1].type == SQUARE_PROPERTY) {
                         board[i-1].current_price = reverse ? pct_revert(board[i-1].current_price, -10)
                                                            : pct_apply  (board[i-1].current_price, -10);
                     }
                     if (i < TOTAL_SQUARES - 1 && board[i+1].type == SQUARE_PROPERTY) {
                         board[i+1].current_price = reverse ? pct_revert(board[i+1].current_price, -10)
                                                            : pct_apply  (board[i+1].current_price, -10);
                     }
                 }
                 break;
        default: break;
    }
}

void card_draw_regional(BoardSquare board[], GameState *state) {
    /* only one card active at a time (Section 2.10) */
    if ((*state).active_regional_card >= 0) return;

    int idx = rand() % REGIONAL_CARD_COUNT;
    const RegionalCard *card = &REGIONAL_CARDS[idx];

    (*state).active_regional_card = idx;
    (*state).regional_rounds      = REGIONAL_CARD_ROUNDS;

    card_apply_regional(board, idx, false);

    printf("\nRegional Development Card\n-----------------------\n%s\n%s\n",
           (*card).name, (*card).effect);
}

void card_expire_regional(BoardSquare board[], GameState *state) {
    if ((*state).active_regional_card < 0 || (*state).regional_rounds > 0) return;

    card_apply_regional(board, (*state).active_regional_card, true);
    printf("Regional Development Card '%s' has expired.\n",
           REGIONAL_CARDS[(*state).active_regional_card].name);

    (*state).active_regional_card = -1;
}

void econ_apply_inflation(BoardSquare board[], GameState *state) {
    int rate = INFLATION_RATES[rand() % INFLATION_RATE_COUNT];
    (*state).active_inflation_rate = rate;

    printf("\n========================================\n");
    printf("  Inflation Review : %+d%%\n", rate);
    printf("========================================\n");

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        BoardSquare *sq = &board[i];

        if ((*sq).type == SQUARE_PROPERTY || (*sq).type == SQUARE_RAILWAY || (*sq).type == SQUARE_UTILITY) {
            (*sq).current_price  = pct_apply((*sq).current_price,  rate);
            (*sq).mortgage_value = pct_apply((*sq).mortgage_value, rate);
        }
        if ((*sq).type == SQUARE_PROPERTY) {
            (*sq).house_cost = pct_apply((*sq).house_cost, rate);
            (*sq).hotel_cost = pct_apply((*sq).hotel_cost, rate);
            (*sq).base_rent  = pct_apply((*sq).base_rent,  rate);
        }
    }

    /* Small rate fields need the guaranteed-movement helper. */
    (*state).basic_premium_pct         = pct_nudge((*state).basic_premium_pct,         rate);
    (*state).comprehensive_premium_pct = pct_nudge((*state).comprehensive_premium_pct, rate);
    (*state).business_premium_pct      = pct_nudge((*state).business_premium_pct,      rate);
    (*state).repair_cost_pct           = pct_nudge((*state).repair_cost_pct,           rate);
    set_base_interest(state, pct_nudge((*state).current_base_interest, rate));

    printf("Property prices, construction costs and rents adjusted by %+d%%.\n", rate);
    printf("Insurance premiums   -> Basic %d%%  Comprehensive %d%%  Business %d%%\n",
           (*state).basic_premium_pct, (*state).comprehensive_premium_pct, (*state).business_premium_pct);
    printf("Base loan interest   -> %d%%\n", (*state).current_base_interest);
}

void econ_trigger_event(BoardSquare board[], GameState *state) {
    int event = rand() % 8;
    (*state).active_economic_event           = event;
    (*state).economic_event_rounds_remaining = ECONOMIC_EVENT_ROUNDS;

    printf("\nEconomic Event\n\n%s\n\n", ECONOMIC_EVENT_NAMES[event]);

    switch (event) {
        case 0:  /* Tourism Boom */
            (*state).hotel_rent_bonus_pct    = 100;
            (*state).hotel_rent_bonus_rounds = ECONOMIC_EVENT_ROUNDS;
            group_scale_value(board, SOUTHERN_GROUP, 15, false);
            printf("Hotels receive double rent.\n");
            printf("Southern Province properties increase in value by 15%%.\n");
            break;

        case 1:  /* Fuel Crisis */
            (*state).railway_rent_bonus_pct    = 100;
            (*state).railway_rent_bonus_rounds = ECONOMIC_EVENT_ROUNDS;
            (*state).construction_cost_modifier_pct += 20;
            printf("Railway rent doubles. Property development costs increase 20%%.\n");
            break;

        case 2:  /* Heavy Monsoon */
            group_scale_value(board, SOUTHERN_GROUP, -10, false);
            (*state).basic_premium_pct         += 1;
            (*state).comprehensive_premium_pct += 1;
            printf("Flood risk increases. Insurance premiums increase. Coastal properties lose 10%% value.\n");
            break;

        case 3:  /* Economic Recession */
            for (int i = 0; i < TOTAL_SQUARES; i++) {
                if (board[i].type == SQUARE_PROPERTY ||
                    board[i].type == SQUARE_RAILWAY  ||
                    board[i].type == SQUARE_UTILITY) {
                    board[i].current_price = pct_apply(board[i].current_price, -15);
                    board[i].base_rent     = pct_apply(board[i].base_rent,     -10);
                }
            }
            set_base_interest(state, pct_nudge((*state).current_base_interest, 15));
            printf("Property values decrease 15%%. Rent decreases 10%%. Loan interest increases 15%%.\n");
            break;

        case 4:  /* Stock Market Boom */
            for (int i = 0; i < TOTAL_SQUARES; i++) {
                if (board[i].type == SQUARE_PROPERTY ||
                    board[i].type == SQUARE_RAILWAY  ||
                    board[i].type == SQUARE_UTILITY) {
                    board[i].current_price = pct_apply(board[i].current_price, 10);
                }
            }
            set_base_interest(state, pct_nudge((*state).current_base_interest, -10));
            printf("Property values increase 10%%. Loan interest decreases 10%%.\n");
            break;

        case 5:  /* Government Housing Programme */
            (*state).construction_cost_modifier_pct -= 25;
            printf("House construction costs reduce 25%%.\n");
            break;

        case 6:  /* Foreign Investment */
            group_scale_value(board, GROUP_RED,   20, false);
            group_scale_value(board, GROUP_GREEN, 20, false);
            printf("Commercial properties increase 20%%.\n");
            break;

        case 7:  /* Political Unrest */
            (*state).hotel_rent_bonus_pct    = -50;
            (*state).hotel_rent_bonus_rounds = ECONOMIC_EVENT_ROUNDS;
            printf("Riot probability doubles. Hotel rent drops by 50%%.\n");
            break;
    }
}

void econ_expire_event(GameState *state) {
    if ((*state).active_economic_event < 0 ||
        (*state).economic_event_rounds_remaining > 0) return;

    /* undo only the state fields that are not on their own timer */
    switch ((*state).active_economic_event) {
        case 1:
            (*state).construction_cost_modifier_pct -= 20;
            break;
        case 2:
            (*state).basic_premium_pct         -= 1;
            (*state).comprehensive_premium_pct -= 1;
            if ((*state).basic_premium_pct < 1)         (*state).basic_premium_pct = 1;
            if ((*state).comprehensive_premium_pct < 1) (*state).comprehensive_premium_pct = 1;
            break;
        case 5:
            (*state).construction_cost_modifier_pct += 25;
            break;
        default:
            break;
    }

    printf("Economic Event '%s' has ended.\n",
           ECONOMIC_EVENT_NAMES[(*state).active_economic_event]);
    (*state).active_economic_event = -1;
}

void gov_apply_regulation(BoardSquare board[], GameState *state) {
    (void)board;

    int reg = rand() % 8;
    (*state).active_gov_regulation           = reg;
    (*state).gov_regulation_rounds_remaining = GOV_REGULATION_ROUNDS;

    printf("\nGovernment Regulation\n\n%s\n\n", GOV_REGULATION_NAMES[reg]);

    switch (reg) {
        case 0:
            (*state).income_tax_amount += ((*state).income_tax_amount * 50) / 100;
            printf("Income Tax increases by 50%%. Now LKR %d.\n", (*state).income_tax_amount);
            break;
        case 1:
            set_base_interest(state, (*state).current_base_interest - 2);
            printf("Loan interest decreases by 2%%.\n");
            break;
        case 2:
            (*state).construction_cost_modifier_pct -= 30;
            printf("House construction costs reduce 30%%.\n");
            break;
        case 3:
            (*state).construction_cost_modifier_pct += 25;
            printf("Hotels incur an annual maintenance tax of 25%% of property value.\n");
            break;
        case 4:
            (*state).railway_rent_bonus_pct   += 25;
            (*state).railway_rent_bonus_rounds = GOV_REGULATION_ROUNDS;
            printf("Railway rents increase 25%%.\n");
            break;
        case 5:
            (*state).utility_rent_bonus_pct   += 20;
            (*state).utility_rent_bonus_rounds = GOV_REGULATION_ROUNDS;
            printf("Utility rents increase 20%%.\n");
            break;
        case 6:
            (*state).basic_premium_pct         = pct_nudge((*state).basic_premium_pct,         -15);
            (*state).comprehensive_premium_pct = pct_nudge((*state).comprehensive_premium_pct, -15);
            (*state).business_premium_pct      = pct_nudge((*state).business_premium_pct,      -15);
            printf("Insurance premiums decrease 15%%. Coverage remains unchanged.\n");
            break;
        case 7:
            (*state).max_undeveloped_properties = 3;
            printf("Players may own at most three undeveloped properties.\n");
            break;
    }
}

/* FIX: cases 1 and 3 had no undo at all, so "Reduce Loan Interest" and
   "Luxury Property Tax" accumulated permanently every 20 rounds. */
void gov_expire_regulation(GameState *state) {
    if ((*state).active_gov_regulation < 0 ||
        (*state).gov_regulation_rounds_remaining > 0) return;

    switch ((*state).active_gov_regulation) {
        case 0: (*state).income_tax_amount = 1000;                    break;
        case 1: set_base_interest(state, (*state).current_base_interest + 2);                  break;
        case 2: (*state).construction_cost_modifier_pct += 30;        break;
        case 3: (*state).construction_cost_modifier_pct -= 25;        break;
        case 4: (*state).railway_rent_bonus_pct -= 25;                break;
        case 5: (*state).utility_rent_bonus_pct -= 20;                break;
        case 6: (*state).basic_premium_pct         = pct_nudge((*state).basic_premium_pct,          15);
                (*state).comprehensive_premium_pct = pct_nudge((*state).comprehensive_premium_pct,  15);
                (*state).business_premium_pct      = pct_nudge((*state).business_premium_pct,       15);
                break;
        case 7: (*state).max_undeveloped_properties = -1;             break;
        default: break;
    }

    printf("Government Regulation '%s' has expired.\n",
           GOV_REGULATION_NAMES[(*state).active_gov_regulation]);
    (*state).active_gov_regulation = -1;
}

static int card_pick_random_square(BoardSquare board[], int mode) {
    int candidates[TOTAL_SQUARES];
    int count = 0;

    for (int i = 0; i < TOTAL_SQUARES; i++) {
        bool match = false;
        if (mode == 0) {          /* coastal (Southern / yellow) property */
            match = (board[i].group == SOUTHERN_GROUP);
        } else if (mode == 1) {   /* any developed property */
            match = (board[i].houses > 0 || board[i].has_hotel);
        } else {                  /* any purchasable square */
            match = (board[i].type == SQUARE_PROPERTY ||
                     board[i].type == SQUARE_RAILWAY  ||
                     board[i].type == SQUARE_UTILITY);
        }
        if (match) candidates[count++] = i;
    }

    if (count == 0) return -1;
    return candidates[rand() % count];
}

void card_draw_national(BoardSquare board[], Player players[], GameState *state, int player_id) {
    int idx = (*state).national_card_deck_index;
    (*state).national_card_deck_index = (idx + 1) % NATIONAL_CARD_COUNT;   /* card returns to the bottom */

    Player *p = &players[player_id];
    (*state).active_national_event = idx;
    (*state).national_event_rounds = 15;
    (*state).event_affected_player = player_id;

    printf("\n%s drew a National Event Card.\n\n%s\n", (*p).name, NATIONAL_CARD_NAMES[idx]);

    switch (idx) {
        case 0:  /* Tourism Hype */
            (*state).hotel_rent_bonus_pct = 100;
            (*state).hotel_rent_bonus_rounds = 5;
            break;

        case 1:  /* Fuel Shortage */
            (*state).railway_rent_bonus_pct = 100;
            (*state).railway_rent_bonus_rounds = 5;
            break;

        case 2: { /* Heavy Floods - random coastal property damaged */
            int hit = card_pick_random_square(board, 0);
            if (hit >= 0) {
                board[hit].condition = 0;
                printf("%s was damaged by flooding.\n", board[hit].name);
            }
            break;
        }

        case 3: { /* Political Rally - one random property closed for 2 rounds */
            int hit = card_pick_random_square(board, 2);
            if (hit >= 0) {
                board[hit].is_closed     = true;
                board[hit].closed_rounds = 2;
                printf("%s is closed for 2 rounds.\n", board[hit].name);
            }
            break;
        }

        case 4:  /* Stock Market Rise */
            type_scale_value(board, SQUARE_PROPERTY, 10, false);
            break;

        case 5:  /* Economic Downturn */
            type_scale_value(board, SQUARE_PROPERTY, -15, false);
            break;

        case 6:  /* Housing Subsidy */
            (*state).construction_cost_modifier_pct -= 30;
            break;

        case 7:  /* Interest Rate Cut */
            set_base_interest(state, (*state).current_base_interest - 2);
            break;

        case 8:  /* Interest Rate Increase */
            set_base_interest(state, (*state).current_base_interest + 2);
            break;

        case 9:  /* Tax Amnesty */
            for (int i = 0; i < MAX_PLAYERS; i++) {
                if (!players[i].is_bankrupt) players[i].cash += 2000;
            }
            break;

        case 10: /* Power Failure */
            (*state).utility_rent_bonus_pct = -50;
            (*state).utility_rent_bonus_rounds = 3;
            break;

        case 11: /* Foreign Funding */
            group_scale_value(board, GROUP_RED,   15, false);
            group_scale_value(board, GROUP_GREEN, 15, false);
            break;

        case 12: /* Port Expansion */
            type_scale_value(board, SQUARE_RAILWAY, 20, false);
            break;

        case 13: /* Festival Season */
            (*state).hotel_rent_bonus_pct = 50;
            (*state).hotel_rent_bonus_rounds = 15;
            break;

        case 14: /* Labour Strike  */
        case 15: /* Insurance Discount */
            break;

        case 16: /* Property Revaluation */
            group_scale_value(board, (PropertyGroup)(GROUP_BROWN + rand() % 8), 15, false);
            break;

        case 17: /* Currency Depreciation */
            (*state).construction_cost_modifier_pct += 10;
            break;

        case 18: { /* Government Grant */
            int lucky = rand() % MAX_PLAYERS;
            players[lucky].cash += 5000;
            printf("%s receives LKR 5,000.\n", players[lucky].name);
            break;
        }

        case 19: { /* National Disaster - random developed property damaged */
            int hit = card_pick_random_square(board, 1);
            if (hit >= 0) {
                board[hit].condition = 0;
                printf("%s was damaged.\n", board[hit].name);
            }
            break;
        }
    }
}

void event_tick_timers(BoardSquare board[], GameState *state) {
    if (state == NULL) return;

    if ((*state).national_event_rounds > 0) {
        (*state).national_event_rounds--;
        if ((*state).national_event_rounds == 0) (*state).active_national_event = -1;
    }

    if ((*state).hotel_rent_bonus_rounds > 0) {
        (*state).hotel_rent_bonus_rounds--;
        if ((*state).hotel_rent_bonus_rounds == 0) (*state).hotel_rent_bonus_pct = 0;
    }
    if ((*state).railway_rent_bonus_rounds > 0) {
        (*state).railway_rent_bonus_rounds--;
        if ((*state).railway_rent_bonus_rounds == 0) (*state).railway_rent_bonus_pct = 0;
    }
    if ((*state).utility_rent_bonus_rounds > 0) {
        (*state).utility_rent_bonus_rounds--;
        if ((*state).utility_rent_bonus_rounds == 0) (*state).utility_rent_bonus_pct = 0;
    }

    /* FIX: only count down here. The group is cleared by
       market_expire() AFTER it has undone the price
       changes - clearing it here made the undo unreachable. */
    if ((*state).boom_rounds    > 0) (*state).boom_rounds--;
    if ((*state).decline_rounds > 0) (*state).decline_rounds--;

    if ((*state).economic_event_rounds_remaining > 0) {
        (*state).economic_event_rounds_remaining--;
        econ_expire_event(state);
    }
    if ((*state).gov_regulation_rounds_remaining > 0) {
        (*state).gov_regulation_rounds_remaining--;
        gov_expire_regulation(state);
    }
    if ((*state).regional_rounds > 0) {
        (*state).regional_rounds--;
        card_expire_regional(board, state);
    }

    /* FIX: closed_rounds was set by the Political Rally card but nothing
       ever counted it down, so the square stayed closed and rentless for
       the rest of the game. */
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        if (board[i].closed_rounds > 0) {
            board[i].closed_rounds--;
            if (board[i].closed_rounds == 0 && board[i].is_closed) {
                board[i].is_closed = false;
                printf("%s has reopened.\n", board[i].name);
            }
        }
    }
}

/* Rule-LK 36: display the active market conditions at the end of every round. */
void report_market_conditions(GameState *state) {
    printf("\n=========================================\n");
    printf("Current Market Conditions\n");
    printf("=========================================\n");

    printf("\nMarket Boom\n-------------\n");
    if ((*state).boom_group != GROUP_NONE) {
        printf("%s (+20%%)\nRounds Remaining : %d\n", board_group_label((*state).boom_group), (*state).boom_rounds);
    } else {
        printf("None\n");
    }

    printf("\nMarket Decline\n----------------\n");
    if ((*state).decline_group != GROUP_NONE) {
        printf("%s (-15%%)\nRounds Remaining : %d\n", board_group_label((*state).decline_group), (*state).decline_rounds);
    } else {
        printf("None\n");
    }

    printf("\nRegional Development\n-----------------------\n");
    if ((*state).active_regional_card >= 0) {
        printf("%s\nRounds Remaining : %d\n",
               REGIONAL_CARDS[(*state).active_regional_card].name, (*state).regional_rounds);
    } else {
        printf("None\n");
    }

    printf("\nInflation\n------------\n%+d%%\n", (*state).active_inflation_rate);
    printf("\nCurrent Loan Interest\n-----------------------\n%d%%\n", (*state).current_base_interest);
    printf("\n=========================================\n");
}