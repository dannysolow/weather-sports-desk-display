#include "pages.h"
#include <stddef.h>

const page_def_t k_pages[] = {
    { PAGE_WEATHER, 0, NULL, NULL, NULL, 20 },
    { PAGE_WEATHER, 1, NULL, NULL, NULL, 15 },
    { PAGE_PLACEHOLDER, 0, "Ravens", "Schedule",
      "Next few games, record and last result.", 12 },
    { PAGE_PLACEHOLDER, 0, "Orioles", "Schedule",
      "Next few games, including spring training.", 12 },
    { PAGE_PLACEHOLDER, 0, "St. Louis CITY SC", "Schedule",
      "Next few matches, including playoffs.", 12 },
    { PAGE_PLACEHOLDER, 0, "Tides", "Manatee River",
      "Today\xE2\x80\x99s high and low tides, moon phase, sunrise and sunset.", 12 },
    { PAGE_PLACEHOLDER, 0, "Garden", "Quote of the day",
      "A garden quote for the day, with a frost warning when it gets cold.", 12 },
};
const int k_n_pages = sizeof k_pages / sizeof k_pages[0];
