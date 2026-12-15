#include "pages.h"
#include <stddef.h>

/* PAGE_TEAM place values follow ui_team_t (ui.h): 0 Ravens, 1 Orioles, 2 CITY. */
const page_def_t k_pages[] = {
    { PAGE_WEATHER, 0, NULL, NULL, NULL, 20 },
    { PAGE_WEATHER, 1, NULL, NULL, NULL, 15 },
    { PAGE_TEAM, 0, NULL, NULL, NULL, 12 },
    { PAGE_TEAM, 1, NULL, NULL, NULL, 12 },
    { PAGE_TEAM, 2, NULL, NULL, NULL, 12 },
    { PAGE_TIDES, 1, "Tides, Manatee River", "Redfish Point, 5 mi from Parrish \xC2\xB7 NOAA", NULL, 12 },
    { PAGE_GARDEN, 0, NULL, NULL, NULL, 12 },
};
const int k_n_pages = sizeof k_pages / sizeof k_pages[0];
