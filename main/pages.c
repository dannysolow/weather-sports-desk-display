#include "pages.h"
#include <stddef.h>

/* PAGE_TEAM place values follow ui_team_t (ui.h): 0 Ravens, 1 Orioles, 2 CITY. */
const page_def_t k_pages[] = {
    { PAGE_WEATHER, 0, NULL, NULL, NULL, 20 },
    { PAGE_WEATHER, 1, NULL, NULL, NULL, 15 },
    { PAGE_TEAM, 0, NULL, NULL, NULL, 12 },
    { PAGE_TEAM, 1, NULL, NULL, NULL, 12 },
    { PAGE_TEAM, 2, NULL, NULL, NULL, 12 },
    { PAGE_PLACEHOLDER, 0, "Tides", "Manatee River",
      "Today\xE2\x80\x99s high and low tides, moon phase, sunrise and sunset.", 12 },
    { PAGE_PLACEHOLDER, 0, "Garden", "Quote of the day",
      "A garden quote for the day, with a frost warning when it gets cold.", 12 },
};
const int k_n_pages = sizeof k_pages / sizeof k_pages[0];
