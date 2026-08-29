#ifndef TYPES_H
#define TYPES_H

#include<stdio.h>
#include<stdlib.h>
#include<stdbool.h>
#include<string.h>
#include<time.h>

// ---------- board / player limits ---------- //
#define TOTAL_SQUARES 40
#define MAX_PLAYERS   4
#define MAX_ROUNDS    500
#define INITIAL_CASH  30000

//Board index of the Jail / Just Visiting square (Table 1). //
#define JAIL_SQUARE_INDEX 10

/* ---------- loans (Rule-LK 1..7) ---------- */
#define LOAN_MAX_PCT        75
#define LOAN_DEFAULT_ROUNDS 20

/* ---------- insurance (Section 1.2, Rule-LK 8..11) ---------- */
#define INSURANCE_DURATION              20
#define INSURANCE_WARNING_AT             3
#define BASIC_PREMIUM_PCT                5
#define COMPREHENSIVE_PREMIUM_PCT       10
#define BUSINESS_PREMIUM_PCT            15
#define BASIC_COMPENSATION_PCT          80
#define COMPREHENSIVE_COMPENSATION_PCT 100
#define BUSINESS_COMPENSATION_PCT      100
#define REPAIR_COST_PCT                 20

/* ---------- depreciation (Rule-LK 15..17) ---------- */
#define DEPRECIATION_AGE_START 50
#define DEPRECIATION_INTERVAL   5
#define DEPRECIATION_STEP_PCT   1
#define DEPRECIATION_MAX_PCT   30
#define RENOVATION_COST_PCT    10

/* ---------- building condition (Rule-LK 25..29) ---------- */
#define CONDITION_DECAY_PER_ROUND      2
#define HOUSE_MAINTENANCE_PCT          5
#define HOTEL_MAINTENANCE_PCT          8
#define MAINTENANCE_NEGLECT_LIMIT     20
#define STRUCTURAL_VALUE_LOSS_PCT     15
#define STRUCTURAL_RENT_LOSS_PCT      25
#define STRUCTURAL_MAINT_INCREASE_PCT 50
#define DAMAGED_RENOVATION_PCT        25

/* ---------- misc gameplay ---------- */
#define HOTEL_RENT_MULTIPLIER 10
#define JAIL_FINE            300
#define MAX_JAIL_TURNS         3
#define AUCTION_BID_INCREMENT 250
#define OPPORTUNISTIC_INSURANCE_THRESHOLD 6000
#define GROUP_COUNT 9 //with group none//
#define NAME_LEN 48

typedef enum {
    SQUARE_START, SQUARE_PROPERTY, SQUARE_EVENT, SQUARE_TAX, SQUARE_RAILWAY,
    SQUARE_JAIL, SQUARE_UTILITY, SQUARE_INSURANCE, SQUARE_FREE_PARKING,
    SQUARE_GO_TO_JAIL, SQUARE_BANK
} SquareType;

typedef enum {
    GROUP_NONE = 0, GROUP_BROWN, GROUP_LIGHT_BLUE, GROUP_PINK, GROUP_ORANGE,
    GROUP_RED, GROUP_YELLOW, GROUP_GREEN, GROUP_DARK_BLUE
} PropertyGroup;

typedef enum {
    INSURANCE_NONE = 0, INSURANCE_BASIC,
    INSURANCE_COMPREHENSIVE, INSURANCE_BUSINESS
} InsuranceType;

typedef enum {
    STRATEGY_AGGRESSIVE, STRATEGY_CONSERVATIVE,
    STRATEGY_RISK_TAKER, STRATEGY_OPPORTUNISTIC
} AIStrategy;

typedef enum {
    DISASTER_FIRE, DISASTER_FLOOD, DISASTER_RIOT,
    DISASTER_BUILDING_COLLAPSE, DISASTER_ELECTRICAL
} DisasterType;

typedef struct {
    int           index;
    char          name;
    SquareType    type;
    PropertyGroup group;

    int base_price;      /* original list price - depreciation baseline */
    int current_price;   /* live market value (inflation / booms / events) */
    int base_rent;
    int house_cost;
    int hotel_cost;
    int mortgage_value;

    int  owner_id;       /* -1 == owned by the Bank */
    int  houses;         /* invariant: 0..4 */
    bool has_hotel;
    int  condition;      /* 0..100 (Rule-LK 25) */

    bool is_closed;
    int  closed_rounds;

    bool is_mortgaged;
    bool is_loan_locked;

    InsuranceType insurance_type;
    int           insurance_rounds_remaining;
    bool          insurance_reminder_sent;

    int  property_age;
    int  rounds_since_maintenance;
    bool structural_damage;
} BoardSquare;

typedef struct {
    int        id;               /* fixed for the whole game == array slot */
    char       name[NAME_LEN];
    AIStrategy strategy;

    int  cash;
    int  position;
    int  dice;

    bool in_jail;
    int  jail_turns;
    bool is_bankrupt;

    bool has_active_loan;
    int  loan_amount;
    int  loan_rounds_remaining;
    int  loan_interest_rate;

    bool suffered_recent_loss;
} Player;

typedef struct {
    int current_round;
    int active_inflation_rate;
    int current_base_interest;

    PropertyGroup boom_group;
    int           boom_rounds;
    PropertyGroup decline_group;
    int           decline_rounds;

    int active_regional_card;
    int regional_rounds;

    int active_national_event;
    int national_event_rounds;
    int event_affected_player;

    int active_economic_event;
    int economic_event_rounds_remaining;

    int active_gov_regulation;
    int gov_regulation_rounds_remaining;

    int national_card_deck_index;

    int income_tax_amount;
    int hotel_rent_bonus_pct;
    int hotel_rent_bonus_rounds;
    int railway_rent_bonus_pct;
    int railway_rent_bonus_rounds;
    int utility_rent_bonus_pct;
    int utility_rent_bonus_rounds;
    int construction_cost_modifier_pct;
    int max_undeveloped_properties;

    int basic_premium_pct;
    int comprehensive_premium_pct;
    int business_premium_pct;
    int repair_cost_pct;

    int group_last_boom_round[GROUP_COUNT];
    int group_last_decline_round[GROUP_COUNT];
} GameState;

typedef struct {
    const char   *name;
    const char   *effect;
    PropertyGroup groups[3];
    int           square_index;
    int           pct;
} RegionalCard;

/* ---------- board.c ---------- */
void board_init(BoardSquare board[]);
int  board_roll_dice(void);
void board_award_go_bonus(Player *player);
const char *board_group_label(PropertyGroup g);

/* ---------- players.c ---------- */
void player_init_all(Player players[]);
void order_determine(Player players[], int order[]);                    /* CHANGED */
void order_sort_by_roll(Player players[], int order[], int n);               /* CHANGED */
void order_reroll_tied(Player players[], int order[], int start, int end);  /* CHANGED */

/* ---------- finance.c ---------- */
int  loan_max_amount(Player *player, BoardSquare board[]);
bool loan_take(Player *player, BoardSquare board[], GameState *state, int requested_amount);
void loan_repay(Player *player, BoardSquare board[], int amount);
void loan_accrue_interest(Player *player);
void loan_check_default(Player *player, BoardSquare board[]);

int  ins_premium(BoardSquare *prop, InsuranceType type, GameState *state);
bool ins_buy(Player *player, BoardSquare *prop, InsuranceType type, GameState *state);
void ins_tick_policies(BoardSquare board[]);
int  disaster_strike(BoardSquare board[], Player players[], DisasterType disaster, GameState *state);

bool money_pay_or_bankrupt(Player *payer, Player *creditor, BoardSquare board[],
                     int total_squares, int amount, const char *reason);   /* NEW */
void tax_income(Player *player, BoardSquare *sq, BoardSquare board[],
                int total_squares, GameState *state);                      /* CHANGED */
void tax_development_levy(Player *player, BoardSquare *sq,
                                       BoardSquare board[], int total_squares);
void player_declare_bankrupt(Player *player, Player *creditor, BoardSquare board[], int total_squares);

void prop_age_all(BoardSquare board[]);
void prop_depreciate_all(BoardSquare board[]);
int  prop_renovate(Player *player, BoardSquare *prop);
void build_decay_all(BoardSquare board[]);
int  rent_condition_factor(int condition);
bool build_maintain(Player *player, BoardSquare *prop);
void build_check_damage(BoardSquare board[]);
int  build_repair_damage(Player *player, BoardSquare *prop);

int  rent_calculate(BoardSquare board[], int square_index, int dice_roll, int owned_count);

void ai_decide_loan(Player *player, BoardSquare board[], GameState *state);
void ai_decide_maintenance(Player *player, BoardSquare *prop);
void ai_decide_repayment(Player *player, BoardSquare board[], GameState *state);
void ai_decide_renovation(Player *player, BoardSquare *prop);

/* ---------- game.c ---------- */
void turn_play(Player *player, Player players[], BoardSquare board[], GameState *state);
void auction_run(BoardSquare *sq, Player players[], int total_players);
void ai_decide_purchase(Player *player, BoardSquare board[], int square_index,
                         Player players[], int player_index, GameState *state);
void property_complete_sale(Player players[], int id, BoardSquare board[], int index);
void ai_decide_insurance(Player *player, BoardSquare board[], GameState *state);

void game_run(Player players[], BoardSquare board[], GameState *state, int order[]); /* CHANGED */
void game_declare_winner(Player players[], BoardSquare board[]);

void jail_send(Player *player);
void jail_take_turn(Player *player, BoardSquare board[], int total_squares);

bool group_is_monopoly(Player *player, BoardSquare board[], int total_squares, PropertyGroup group);
bool build_construct(Player *player, BoardSquare *sq, BoardSquare board[],
                     int total_squares, GameState *state);              /* CHANGED */
void ai_phase_build(Player *player, BoardSquare board[],
                      int total_squares, GameState *state);              /* CHANGED */
void ai_phase_maintain(Player *player, BoardSquare board[]);
void ai_phase_unmortgage(Player *player, BoardSquare board[], int total_squares);
bool money_raise_cash(Player *player, BoardSquare board[], int total_squares, int amount_needed);

bool money_mortgage(Player *player, BoardSquare *sq);
bool money_unmortgage(Player *player, BoardSquare *sq);
void rent_collect(Player *player, BoardSquare *sq, Player players[],
                 BoardSquare board[], int total_squares);

/* ---------- events.c ---------- */
void state_init(GameState *state);
void market_review(BoardSquare board[], GameState *state);
void market_expire(BoardSquare board[], GameState *state);
void card_draw_regional(BoardSquare board[], GameState *state);  /* CHANGED (renamed) */
void card_expire_regional(BoardSquare board[], GameState *state);
void econ_trigger_event(BoardSquare board[], GameState *state);
void econ_expire_event(GameState *state);
void econ_apply_inflation(BoardSquare board[], GameState *state);
void gov_apply_regulation(BoardSquare board[], GameState *state);
void gov_expire_regulation(GameState *state);
void card_draw_national(BoardSquare board[], Player players[], GameState *state, int player_id);
void event_tick_timers(BoardSquare board[], GameState *state);
void report_market_conditions(GameState *state);

#endif // TYPES_H//