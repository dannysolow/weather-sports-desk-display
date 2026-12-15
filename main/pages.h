#pragma once
/* The rotating screens (design direction A: one thing per screen). Each entry is a
 * placeholder until its milestone builds the real screen; see docs/PLAN.md.
 * Weather pages take their title and subtitle from the place in settings. */

typedef enum { PAGE_PLACEHOLDER, PAGE_WEATHER, PAGE_TEAM, PAGE_TIDES, PAGE_GARDEN } page_kind_t;

typedef struct {
    page_kind_t kind;
    int place;          /* PAGE_WEATHER: index into settings place[]; PAGE_TEAM: ui_team_t; PAGE_TIDES: place for the sun */
    const char *title;  /* header, e.g. "Ellicott City" */
    const char *sub;    /* next to the title, e.g. "Weather" */
    const char *body;   /* placeholder note */
    int show_s;         /* seconds on screen per rotation */
} page_def_t;

extern const page_def_t k_pages[];
extern const int k_n_pages;
