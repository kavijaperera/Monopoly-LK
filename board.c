#include "types.h"
#define SET_NAME(idx, str) snprintf(board[idx].name,sizeof(board[idx].name),"%s",(str))

/* Readable group names for the Rule-LK 36 market report. */
const char *board_group_label(PropertyGroup g) {
    switch (g) {
        case GROUP_BROWN:      return "Brown";
        case GROUP_LIGHT_BLUE: return "Light Blue";
        case GROUP_PINK:       return "Pink";
        case GROUP_ORANGE:     return "Orange";
        case GROUP_RED:        return "Red";
        case GROUP_YELLOW:     return "Yellow";
        case GROUP_GREEN:      return "Green";
        case GROUP_DARK_BLUE:  return "Dark Blue";
        case GROUP_NONE:       return "None";
        default:               return "Unknown";
    }
}

void board_init(BoardSquare board[]) {

    /* 1. Blank every square to a known-good default first, so no field is
          ever read uninitialised even for squares we do not describe below. */
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        board[i].index = i;
        board[i].name = '\0';
        board[i].type  = SQUARE_PROPERTY;
        board[i].group = GROUP_NONE;

        board[i].current_price = 0;
        board[i].base_price    = 0;
        board[i].base_rent     = 0;
        board[i].house_cost    = 0;
        board[i].hotel_cost    = 0;
        board[i].mortgage_value = 0;

        board[i].owner_id  = -1;
        board[i].houses    = 0;
        board[i].has_hotel = false;
        board[i].condition = 100;

        board[i].is_closed     = false;
        board[i].closed_rounds = 0;

        board[i].is_mortgaged   = false;
        board[i].is_loan_locked = false;

        board[i].insurance_type            = INSURANCE_NONE;
        board[i].insurance_rounds_remaining = 0;
        board[i].insurance_reminder_sent    = false;

        board[i].property_age            = 0;
        board[i].rounds_since_maintenance = 0;
        board[i].structural_damage        = false;
    }

    /* 2. Table 1 - Board Layout of Monopoly-LK */
    SET_NAME(0, "GO");                                board[0].type = SQUARE_START;

    SET_NAME(1, "Pettah");                            board[1].type = SQUARE_PROPERTY; board[1].group = GROUP_BROWN;
    board[1].base_price = 1500;  board[1].house_cost = 500;  board[1].hotel_cost = 2000;  board[1].mortgage_value = 750;  board[1].base_rent = 100;

    SET_NAME(2, "Community Development Fund");        board[2].type = SQUARE_EVENT;

    SET_NAME(3, "Maradana");                          board[3].type = SQUARE_PROPERTY; board[3].group = GROUP_BROWN;
    board[3].base_price = 1800;  board[3].house_cost = 500;  board[3].hotel_cost = 2000;  board[3].mortgage_value = 750;  board[3].base_rent = 120;

    SET_NAME(4, "Income Tax");                        board[4].type = SQUARE_TAX;

    SET_NAME(5, "Colombo Fort Railway Station");      board[5].type = SQUARE_RAILWAY;
    board[5].base_price = 4000;  board[5].mortgage_value = 2000;

    SET_NAME(6, "Bambalapitiya");                     board[6].type = SQUARE_PROPERTY; board[6].group = GROUP_LIGHT_BLUE;
    board[6].base_price = 2500;  board[6].house_cost = 750;  board[6].hotel_cost = 3000;  board[6].mortgage_value = 1250; board[6].base_rent = 180;

    SET_NAME(7, "National Event Card");               board[7].type = SQUARE_EVENT;

    SET_NAME(8, "Wellawatte");                        board[8].type = SQUARE_PROPERTY; board[8].group = GROUP_LIGHT_BLUE;
    board[8].base_price = 2700;  board[8].house_cost = 750;  board[8].hotel_cost = 3000;  board[8].mortgage_value = 1250; board[8].base_rent = 200;

    SET_NAME(9, "Mount Lavinia");                     board[9].type = SQUARE_PROPERTY; board[9].group = GROUP_LIGHT_BLUE;
    board[9].base_price = 3000;  board[9].house_cost = 750;  board[9].hotel_cost = 3000;  board[9].mortgage_value = 1250; board[9].base_rent = 220;

    SET_NAME(10, "Jail / Just Visiting");             board[10].type = SQUARE_JAIL;

    SET_NAME(11, "Nugegoda");                         board[11].type = SQUARE_PROPERTY; board[11].group = GROUP_PINK;
    board[11].base_price = 3500; board[11].house_cost = 1000; board[11].hotel_cost = 4000; board[11].mortgage_value = 1750; board[11].base_rent = 260;

    SET_NAME(12, "Ceylon Electricity Board");         board[12].type = SQUARE_UTILITY;
    board[12].base_price = 3000; board[12].mortgage_value = 1500;

    SET_NAME(13, "Maharagama");                       board[13].type = SQUARE_PROPERTY; board[13].group = GROUP_PINK;
    board[13].base_price = 3800; board[13].house_cost = 1000; board[13].hotel_cost = 4000; board[13].mortgage_value = 1750; board[13].base_rent = 280;

    SET_NAME(14, "Kottawa");                          board[14].type = SQUARE_PROPERTY; board[14].group = GROUP_PINK;
    board[14].base_price = 4000; board[14].house_cost = 1000; board[14].hotel_cost = 4000; board[14].mortgage_value = 1750; board[14].base_rent = 300;

    SET_NAME(15, "Kandy Railway Station");            board[15].type = SQUARE_RAILWAY;
    board[15].base_price = 4000; board[15].mortgage_value = 2000;

    SET_NAME(16, "Negombo");                          board[16].type = SQUARE_PROPERTY; board[16].group = GROUP_ORANGE;
    board[16].base_price = 4500; board[16].house_cost = 1250; board[16].hotel_cost = 5000; board[16].mortgage_value = 2250; board[16].base_rent = 350;

    SET_NAME(17, "Sri Lanka Insurance");              board[17].type = SQUARE_INSURANCE;

    SET_NAME(18, "Katunayake");                       board[18].type = SQUARE_PROPERTY; board[18].group = GROUP_ORANGE;
    board[18].base_price = 4700; board[18].house_cost = 1250; board[18].hotel_cost = 5000; board[18].mortgage_value = 2250; board[18].base_rent = 370;

    SET_NAME(19, "Ja-Ela");                           board[19].type = SQUARE_PROPERTY; board[19].group = GROUP_ORANGE;
    board[19].base_price = 5000; board[19].house_cost = 1250; board[19].hotel_cost = 5000; board[19].mortgage_value = 2250; board[19].base_rent = 400;

    SET_NAME(20, "Free Parking");                     board[20].type = SQUARE_FREE_PARKING;

    /* FIX (Appendix B): Red hotel cost is LKR 6,000, not 5,000. */
    SET_NAME(21, "Kandy City");                       board[21].type = SQUARE_PROPERTY; board[21].group = GROUP_RED;
    board[21].base_price = 5500; board[21].house_cost = 1500; board[21].hotel_cost = 6000; board[21].mortgage_value = 2750; board[21].base_rent = 450;

    SET_NAME(22, "National Event Card");              board[22].type = SQUARE_EVENT;

    SET_NAME(23, "Peradeniya");                       board[23].type = SQUARE_PROPERTY; board[23].group = GROUP_RED;
    board[23].base_price = 5800; board[23].house_cost = 1500; board[23].hotel_cost = 6000; board[23].mortgage_value = 2750; board[23].base_rent = 480;

    SET_NAME(24, "Katugastota");                      board[24].type = SQUARE_PROPERTY; board[24].group = GROUP_RED;
    board[24].base_price = 6000; board[24].house_cost = 1500; board[24].hotel_cost = 6000; board[24].mortgage_value = 2750; board[24].base_rent = 500;

    SET_NAME(25, "Galle Railway Station");            board[25].type = SQUARE_RAILWAY;
    board[25].base_price = 4000; board[25].mortgage_value = 2000;

    SET_NAME(26, "Galle Fort");                       board[26].type = SQUARE_PROPERTY; board[26].group = GROUP_YELLOW;
    board[26].base_price = 6500; board[26].house_cost = 2000; board[26].hotel_cost = 8000; board[26].mortgage_value = 3250; board[26].base_rent = 600;

    SET_NAME(27, "Unawatuna");                        board[27].type = SQUARE_PROPERTY; board[27].group = GROUP_YELLOW;
    board[27].base_price = 6800; board[27].house_cost = 2000; board[27].hotel_cost = 8000; board[27].mortgage_value = 3250; board[27].base_rent = 620;

    SET_NAME(28, "National Water Supply and Drainage Board"); board[28].type = SQUARE_UTILITY;
    board[28].base_price = 3000; board[28].mortgage_value = 1500;

    SET_NAME(29, "Hikkaduwa");                        board[29].type = SQUARE_PROPERTY; board[29].group = GROUP_YELLOW;
    board[29].base_price = 7000; board[29].house_cost = 2000; board[29].hotel_cost = 8000; board[29].mortgage_value = 3250; board[29].base_rent = 650;

    SET_NAME(30, "Go To Jail");                       board[30].type = SQUARE_GO_TO_JAIL;

    SET_NAME(31, "Jaffna Town");                      board[31].type = SQUARE_PROPERTY; board[31].group = GROUP_GREEN;
    board[31].base_price = 8000; board[31].house_cost = 2500; board[31].hotel_cost = 10000; board[31].mortgage_value = 4000; board[31].base_rent = 750;

    SET_NAME(32, "Nallur");                           board[32].type = SQUARE_PROPERTY; board[32].group = GROUP_GREEN;
    board[32].base_price = 8300; board[32].house_cost = 2500; board[32].hotel_cost = 10000; board[32].mortgage_value = 4000; board[32].base_rent = 780;

    SET_NAME(33, "Ceylinco Insurance");               board[33].type = SQUARE_INSURANCE;

    SET_NAME(34, "Trincomalee");                      board[34].type = SQUARE_PROPERTY; board[34].group = GROUP_GREEN;
    board[34].base_price = 8500; board[34].house_cost = 2500; board[34].hotel_cost = 10000; board[34].mortgage_value = 4000; board[34].base_rent = 800;

    SET_NAME(35, "Jaffna Railway Station");           board[35].type = SQUARE_RAILWAY;
    board[35].base_price = 4000; board[35].mortgage_value = 2000;

    SET_NAME(36, "National Event Card");              board[36].type = SQUARE_EVENT;

    SET_NAME(37, "Nuwara Eliya");                     board[37].type = SQUARE_PROPERTY; board[37].group = GROUP_DARK_BLUE;
    board[37].base_price = 10000; board[37].house_cost = 3000; board[37].hotel_cost = 12000; board[37].mortgage_value = 5000; board[37].base_rent = 1000;

    SET_NAME(38, "Bank of Ceylon");                   board[38].type = SQUARE_BANK;

    SET_NAME(39, "Galle Face");                       board[39].type = SQUARE_PROPERTY; board[39].group = GROUP_DARK_BLUE;
    board[39].base_price = 12000; board[39].house_cost = 3000; board[39].hotel_cost = 12000; board[39].mortgage_value = 5000; board[39].base_rent = 1200;

    /* 3. Market value starts equal to the list price. */
    for (int i = 0; i < TOTAL_SQUARES; i++) {
        board[i].current_price = board[i].base_price;
    }
}

/* Two six-sided dice (Rule 3 step 2). */
int board_roll_dice(void) {
    int die1 = rand() % 6 + 1;
    int die2 = rand() % 6 + 1;
    return die1 + die2;
}

/* Rule 4: passing or landing on GO awards LKR 2,000. */
void board_award_go_bonus(Player *player) {
    (*player).cash += 2000;
    printf("%s passed GO.\nCollected LKR 2,000.\nCurrent Balance : LKR %d.\n",
           (*player).name, (*player).cash);
}