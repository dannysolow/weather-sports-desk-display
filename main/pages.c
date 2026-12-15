#include "pages.h"

const page_def_t k_pages[] = {
    { "Ellicott City", "Weather \xC2\xB7 21042",
      "Now, today and the next few days from the National Weather Service.", 20 },
    { "Parrish", "Weather \xC2\xB7 Florida",
      "Now, today and the next few days from the National Weather Service.", 15 },
    { "Ravens", "Schedule",
      "Next few games, record and last result.", 12 },
    { "Orioles", "Schedule",
      "Next few games, including spring training.", 12 },
    { "St. Louis CITY SC", "Schedule",
      "Next few matches, including playoffs.", 12 },
    { "Tides", "Manatee River",
      "Today\xE2\x80\x99s high and low tides, moon phase, sunrise and sunset.", 12 },
    { "Garden", "Quote of the day",
      "A garden quote for the day, with a frost warning when it gets cold.", 12 },
};
const int k_n_pages = sizeof k_pages / sizeof k_pages[0];
