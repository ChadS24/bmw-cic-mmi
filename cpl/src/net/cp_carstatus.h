/*
 * "BMW Status": the car's last known values as a small page, http://192.168.50.1/ (cp_logpage.c serves it), while
 * wireless CarPlay runs. Made for a phone shortcut that fetches and keeps it when the car is left, so no script and
 * nothing from outside in it. A value the car has not told is shown as a dash, never guessed.
 *
 * The setters are called from the HMI thread; the last value stays until a new one comes.
 */
#ifndef CP_CARSTATUS_H
#define CP_CARSTATUS_H

#include <stddef.h>
#include <time.h>

#include "cic/cpl_paths.h"          /* enum cp_car_value */
#include "cic/phone_status.h"       /* struct cpl_phone, struct cpl_route */

#define CP_CARSTATUS_MAX 6144        /* the page always fits */

/* HmiMain's CarData properties (cicplay_car_text, from the plugin): number id's name and its JSON text as HmiMain
 * made it; text NULL or "": HmiMain has given the property back. Any thread. */
void cp_carstatus_cds(int id, const char *name, const char *text);
/* Number id as a row of the /cardata page (HTML, its texts escaped) into buf; its length, 0 if there is none. */
size_t cp_carstatus_cds_row(int id, char *buf, size_t cap);

/* v < 0: not known. Out of any sensible range counts as not known too. */
void cp_carstatus_set(enum cp_car_value what, int v);
/* In CIC units: signed 32 bits, 2^32 = 360 degrees. */
void cp_carstatus_location(int lat, int lon);
/* The phone's battery and signal, and its route's destination and what is left to it, as it tells them over iAP2
 * (cicplay.c; any thread). NULL: the phone is gone, or its route has ended: nothing of it is shown. at: when the route
 * was told, time(NULL): the time left is that much shorter by the time the page is asked for. */
void cp_carstatus_phone(const struct cpl_phone *p);
void cp_carstatus_route(const struct cpl_route *r, time_t at);
/* The page, NUL-terminated. Returns its length. */
size_t cp_carstatus_page(char *out, size_t cap, const struct tm *now);

#endif
