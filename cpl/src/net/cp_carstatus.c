#include "cp_carstatus.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef TANK_TXT
#define TANK_TXT CPL_TANK_TXT
#define TANK_SEEN_TXT CPL_TANK_SEEN_TXT
#endif
#define REFUEL 10                    /* litres: this much more than last time is a visit to the pump */

/* Rows as CPL_LANG_* (cpl_i18n.h). */
static const struct texts {
    const char *code, *as_of, *range, *fuel, *trunk_top, *trunk, *open, *closed, *mileage, *location, *map;
    const char *thousands, *date;
} kTexts[] = {
    {"en", "As of", "Range", "Fuel", "Trunk/roof", "Trunk", "Open", "Closed", "Odometer", "Location", "Open location in Maps", ",", "%Y-%m-%d %H:%M"},
    {"de", "Stand", "Reichweite", "Tank", "Kofferraum/Verdeck", "Kofferraum", "Offen", "Geschlossen", "Kilometerstand", "Standort", "Standort in Karten öffnen", "’", "%d.%m.%Y, %H:%M"},
    {"fr", "État au", "Autonomie", "Réservoir", "Coffre/capote", "Coffre", "Ouvert", "Fermé", "Kilométrage", "Position", "Ouvrir la position dans Plans", " ", "%d/%m/%Y, %H:%M"},
    {"it", "Aggiornato al", "Autonomia", "Serbatoio", "Bagagliaio/capote", "Bagagliaio", "Aperto", "Chiuso", "Chilometraggio", "Posizione", "Apri la posizione in Mappe", ".", "%d/%m/%Y, %H:%M"},
    {"es", "Actualizado", "Autonomía", "Depósito", "Maletero/capota", "Maletero", "Abierto", "Cerrado", "Kilometraje", "Ubicación", "Abrir ubicación en Mapas", ".", "%d/%m/%Y, %H:%M"},
    {"nl", "Stand", "Actieradius", "Tank", "Kofferbak/kap", "Kofferbak", "Open", "Gesloten", "Kilometerstand", "Locatie", "Locatie openen in Kaarten", ".", "%d-%m-%Y, %H:%M"},
    {"pt", "Atualizado", "Autonomia", "Depósito", "Bagageira/capota", "Bagageira", "Aberto", "Fechado", "Quilometragem", "Localização", "Abrir localização no Mapas", ".", "%d/%m/%Y, %H:%M"},
    {"pl", "Stan z", "Zasięg", "Paliwo", "Bagażnik/dach", "Bagażnik", "Otwarte", "Zamknięte", "Przebieg", "Lokalizacja", "Otwórz lokalizację w Mapach", " ", "%d.%m.%Y, %H:%M"},
};
#define LANGS ((int)(sizeof(kTexts) / sizeof(kTexts[0])))

/* The phone's rows, in kTexts' order. */
static const struct phone_texts {
    const char *battery, *charging, *charged, *signal, *route, *destination, *arrival, *time_left, *distance_left;
} kPhoneTexts[] = {
    {"Battery", "charging", "charged", "Signal", "Route", "Destination", "Arrival", "Time left", "Distance left"},
    {"Akku", "lädt", "geladen", "Empfang", "Route", "Ziel", "Ankunft", "Restzeit", "Reststrecke"},
    {"Batterie", "en charge", "chargée", "Réseau", "Itinéraire", "Destination", "Arrivée", "Temps restant", "Distance restante"},
    {"Batteria", "in carica", "carica", "Segnale", "Percorso", "Destinazione", "Arrivo", "Tempo rimanente", "Distanza rimanente"},
    {"Batería", "cargando", "cargada", "Cobertura", "Ruta", "Destino", "Llegada", "Tiempo restante", "Distancia restante"},
    {"Batterij", "laadt op", "opgeladen", "Bereik", "Route", "Bestemming", "Aankomst", "Resterende tijd", "Resterende afstand"},
    {"Bateria", "a carregar", "carregada", "Rede", "Rota", "Destino", "Chegada", "Tempo restante", "Distância restante"},
    {"Bateria", "ładowanie", "naładowana", "Sygnał", "Trasa", "Cel", "Przyjazd", "Pozostały czas", "Pozostały dystans"},
};
typedef char phone_texts_for_all[sizeof(kPhoneTexts) / sizeof(kPhoneTexts[0]) == sizeof(kTexts) / sizeof(kTexts[0]) ? 1 : -1];

static const char kStyle[] =
    ":root{--bg:#f2f2f7;--card:#fff;--text:#000;--sub:#6a6a70;--line:#e1e1e6;--bar:#e5e5ea;--fill:#248a3d;--link:#0066cc;--warn:#b25000}\n"
    "@media(prefers-color-scheme:dark){:root{--bg:#000;--card:#1c1c1e;--text:#fff;--sub:#a0a0a7;--line:#38383a;--bar:#3a3a3c;--fill:#30d158;--link:#409cff;--warn:#ff9f0a}}\n"
    "*{box-sizing:border-box;margin:0}\n"
    "body{font:17px/1.35 -apple-system,system-ui,sans-serif;background:var(--bg);color:var(--text);padding:24px 16px 32px;-webkit-text-size-adjust:100%}\n"
    "main{max-width:480px;margin:0 auto}\n"
    "h1{font-size:34px;line-height:1.15;font-weight:700}\n"
    ".sub{color:var(--sub);font-size:15px}\n"
    ".card{background:var(--card);border-radius:20px;padding:16px;margin-top:16px}\n"
    ".big{font-size:44px;line-height:1.1;font-weight:600;font-variant-numeric:tabular-nums}\n"
    ".big small{font-size:20px;font-weight:500;color:var(--sub)}\n"
    ".bar{height:10px;border-radius:5px;background:var(--bar);margin:14px 0 8px;overflow:hidden}\n"
    ".bar i{display:block;height:100%;border-radius:5px;background:var(--fill)}\n"
    ".row{display:flex;justify-content:space-between;gap:16px;padding:12px 0;border-top:1px solid var(--line)}\n"
    ".row:first-child{border-top:0;padding-top:0}\n"
    ".row:last-child{padding-bottom:0}\n"
    ".row span{color:var(--sub)}\n"
    ".row b{font-weight:500;text-align:right;font-variant-numeric:tabular-nums}\n"
    ".open{color:var(--warn)}\n"
    "a.map{display:block;margin-top:16px;padding:15px;border-radius:20px;background:var(--card);color:var(--link);font-weight:600;text-align:center;text-decoration:none}\n";

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_value[] = {-1, -1, -1, -1, -1, -1,
                        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, /* CP_CAR_DOOR_DRIVER .. CP_CAR_ENGINE */
                        -1,                                             /* CP_CAR_RESERVE */
                        0, 0, 0};
typedef char g_value_has_all[sizeof(g_value) / sizeof(g_value[0]) == CP_CAR_VALUES ? 1 : -1];
static int g_fuel_most;              /* since the start, litres */
static int g_lat, g_lon, g_located;
static struct cpl_phone g_phone;     /* the phone, while g_phone_has */
static struct cpl_route g_route;     /* its route, while g_route_has; told at g_route_at */
static int g_phone_has, g_route_has;
static time_t g_route_at;

/* The most each value can be: more is "not known". */
static const int kMost[] = {3000, 3000000, 200, CP_CAR_OPEN, CP_CAR_OPEN, 1,
                            255, 255, 127, 255, 127, 255, 255, 255, 1, 255, 255, 255, /* CP_CAR_DOOR_DRIVER .. CP_CAR_ENGINE */
                            1,                                                        /* CP_CAR_RESERVE */
                            7, 255, 255};
typedef char most_has_all[sizeof(kMost) / sizeof(kMost[0]) == CP_CAR_VALUES ? 1 : -1];

void cp_carstatus_set(enum cp_car_value what, int v)
{
    if (what < 0 || what >= CP_CAR_VALUES)
        return;
    if (v < 0 || v > kMost[what])
        v = what >= CP_CAR_LANG ? 0 : -1;
    pthread_mutex_lock(&g_lock);
    g_value[what] = v;
    if (what == CP_CAR_FUEL && v > g_fuel_most)
        g_fuel_most = v;
    pthread_mutex_unlock(&g_lock);
}

void cp_carstatus_location(int lat, int lon)
{
    if (!lat && !lon)                /* no position yet */
        return;
    pthread_mutex_lock(&g_lock);
    g_lat = lat;
    g_lon = lon;
    g_located = 1;
    pthread_mutex_unlock(&g_lock);
}

void cp_carstatus_phone(const struct cpl_phone *p)
{
    pthread_mutex_lock(&g_lock);
    g_phone_has = p != NULL && cpl_phone_told(p);
    if (g_phone_has)
        g_phone = *p;
    pthread_mutex_unlock(&g_lock);
}

void cp_carstatus_route(const struct cpl_route *r, time_t at)
{
    pthread_mutex_lock(&g_lock);
    g_route_has = r != NULL && cpl_route_told(r);
    if (g_route_has) {
        g_route = *r;
        g_route_at = at;
    }
    pthread_mutex_unlock(&g_lock);
}

struct out {
    char *b;
    size_t n, cap;
};

static void add(struct out *o, const char *f, ...);

/* s into the page: what HTML reads as its own becomes an entity, a control character a '?'. */
static void add_escaped(struct out *o, const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '<')
            add(o, "&lt;");
        else if (c == '>')
            add(o, "&gt;");
        else if (c == '&')
            add(o, "&amp;");
        else if (c == '"')
            add(o, "&quot;");
        else if (c < 0x20 || c == 0x7f)
            add(o, "?");
        else
            add(o, "%c", c);
    }
}

static void add(struct out *o, const char *f, ...)
{
    va_list a;
    int k;
    if (o->n + 1 >= o->cap)
        return;
    va_start(a, f);
    k = vsnprintf(o->b + o->n, o->cap - o->n, f, a);
    va_end(a);
    if (k > 0)
        o->n = o->n + (size_t)k < o->cap ? o->n + (size_t)k : o->cap - 1;
}

/* 84250 -> 84'250, a dash for what is not known. */
static void number(char *t, size_t cap, int v, const char *thousands)
{
    if (v < 0)
        snprintf(t, cap, "\xe2\x80\x93");
    else if (v < 1000)
        snprintf(t, cap, "%d", v);
    else if (v < 1000000)
        snprintf(t, cap, "%d%s%03d", v / 1000, thousands, v % 1000);
    else
        snprintf(t, cap, "%d%s%03d%s%03d", v / 1000000, thousands, v / 1000 % 1000, thousands, v % 1000);
}

/* The tank's size in litres as set on the stick (TANK_TXT), or 0. */
static int tank_size(void)
{
    int n = 0;
    FILE *f = fopen(TANK_TXT, "r");
    if (!f)
        return 0;
    if (fscanf(f, "%d", &n) != 1 || n < 1 || n > 200)
        n = 0;
    fclose(f);
    return n;
}

/* The fuel level in percent, or -1. The size set on the stick always wins. Without one full is the most that has been in
 * the tank, as the car does not tell its size. That says nothing before the first visit to the pump, so there is no
 * percentage until then. Kept in TANK_SEEN_TXT: the most, the level last time, and whether it has been refuelled. Only
 * on the page's own thread (files), and written only when something changed. */
static int fuel_percent(int fuel, int most)
{
    static int full, last, refuelled, loaded;
    FILE *f;
    int size, ok, was_full = full, was_last = last, was_refuelled = refuelled;
    if (fuel <= 0)
        return -1;
    if (!loaded) {
        loaded = 1;
        f = fopen(TANK_SEEN_TXT, "r");
        if (f) {
            if (fscanf(f, "%d %d %d", &full, &last, &refuelled) != 3 || full < 1 || full > 200 || last < 1 || last > full)
                full = last = refuelled = 0;
            fclose(f);
        }
        was_full = full;
        was_last = last;
        was_refuelled = refuelled;
    }
    if (last && most >= last + REFUEL)
        refuelled = 1;
    if (most > full)
        full = most;
    last = fuel;
    if (full != was_full || last != was_last || refuelled != was_refuelled) {
        f = fopen(TANK_SEEN_TXT ".new", "w");
        if (f) {
            ok = fprintf(f, "%d %d %d\n", full, last, refuelled) > 0;
            ok = fflush(f) == 0 && ok;
            ok = fsync(fileno(f)) == 0 && ok;
            ok = fclose(f) == 0 && ok;
            if (ok)
                rename(TANK_SEEN_TXT ".new", TANK_SEEN_TXT);
        }
    }
    size = tank_size();
    if (size)
        return fuel < size ? fuel * 100 / size : 100;
    return refuelled ? fuel * 100 / full : -1;
}

/* Litres, or gallons with one decimal. */
static void volume(char *t, size_t cap, int litres, int unit, const char *thousands)
{
    int tenths;
    if (litres < 0 || (unit != 2 && unit != 3)) {
        number(t, cap, litres, thousands);
        return;
    }
    tenths = (int)(litres * (unit == 2 ? 2.19969 : 2.64172) + 0.5);
    snprintf(t, cap, "%d%s%d", tenths / 10, strcmp(thousands, ",") && strcmp(thousands, "\xe2\x80\x99") ? "," : ".", tenths % 10);
}

/* km in the car's unit. */
static int distance(int km, int miles)
{
    return km < 0 || !miles ? km : (int)(km * 0.621371 + 0.5);
}

/* Four decimals (about 10 m), with a point in every language: it goes into the map link too. */
static void degrees(char *t, size_t cap, int cic)
{
    double d = (double)cic * (360.0 / 4294967296.0);
    long u = (long)((d < 0 ? -d : d) * 10000.0 + 0.5);
    snprintf(t, cap, "%s%ld.%04ld", d < 0 && u ? "-" : "", u / 10000, u % 10000);
}

/* HmiMain's CarData properties, by number: a name and the JSON text HmiMain made, both as they came. text[0] == 0:
 * none. */
static struct {
    char name[CP_CDS_NAME];
    char text[CP_CDS_TEXT];
} g_cds[CP_CDS_MAX];

void cp_carstatus_cds(int id, const char *name, const char *text)
{
    if (id < 1 || id >= CP_CDS_MAX)
        return;
    pthread_mutex_lock(&g_lock);
    snprintf(g_cds[id].name, sizeof(g_cds[id].name), "%s", name ? name : "");
    snprintf(g_cds[id].text, sizeof(g_cds[id].text), "%s", text ? text : "");
    pthread_mutex_unlock(&g_lock);
}

size_t cp_carstatus_cds_row(int id, char *buf, size_t cap)
{
    struct out o;
    char name[CP_CDS_NAME], text[CP_CDS_TEXT];
    if (id < 1 || id >= CP_CDS_MAX || !cap)
        return 0;
    pthread_mutex_lock(&g_lock);
    memcpy(name, g_cds[id].name, sizeof(name));
    memcpy(text, g_cds[id].text, sizeof(text));
    pthread_mutex_unlock(&g_lock);
    if (!text[0])
        return 0;
    o.b = buf;
    o.n = 0;
    o.cap = cap;
    buf[0] = 0;
    add(&o, "<tr><td>%d<td>", id);
    add_escaped(&o, name);
    add(&o, "<td><code>");
    add_escaped(&o, text);
    add(&o, "</code>\n");
    return o.n;
}

/* The phone's route and the phone itself, each a card of its own and only what the phone has told. The time left is
 * as told, less the time since: the arrival is the page's own time plus that, so it is in the car's clock whatever
 * the phone's is. Texts of the phone's (a destination, a carrier) are escaped. */
static void phone_cards(struct out *o, const struct phone_texts *t, const struct tm *now, int miles)
{
    static const char *const kUnit[] = {"km", "mi", "m", "yd", "ft"};
    struct cpl_phone ph;
    struct cpl_route r;
    int has_phone, has_route;
    time_t at;
    char s[24];

    pthread_mutex_lock(&g_lock);
    ph = g_phone;
    r = g_route;
    has_phone = g_phone_has;
    has_route = g_route_has;
    at = g_route_at;
    pthread_mutex_unlock(&g_lock);

    if (has_route) {
        add(o, "<section class=\"card\"><p class=\"sub\">%s</p>", t->route);
        if (r.destination[0]) {
            add(o, "<p class=\"row\"><span>%s</span><b>", t->destination);
            add_escaped(o, r.destination);
            add(o, "</b></p>");
        }
        if (r.left_s >= 0) {
            long left = r.left_s, minutes;
            if (now) {
                struct tm a = *now;
                time_t page = mktime(&a);
                if (page != (time_t)-1) {
                    long age = (long)(page - at);
                    if (age > 0)
                        left = age < left ? left - age : 0;
                    page += left;
                    if (localtime_r(&page, &a) && strftime(s, sizeof(s), "%H:%M", &a))
                        add(o, "<p class=\"row\"><span>%s</span><b>%s</b></p>", t->arrival, s);
                }
            }
            minutes = (left + 59) / 60;
            if (minutes < 60)
                add(o, "<p class=\"row\"><span>%s</span><b>%ld min</b></p>", t->time_left, minutes);
            else
                add(o, "<p class=\"row\"><span>%s</span><b>%ld h %02ld min</b></p>", t->time_left, minutes / 60, minutes % 60);
        }
        if (r.left[0] && r.unit >= 0) {                 /* as the phone writes it, in the unit it chose */
            add(o, "<p class=\"row\"><span>%s</span><b>", t->distance_left);
            add_escaped(o, r.left);
            add(o, " %s</b></p>", kUnit[r.unit]);
        } else if (r.left_m >= 0) {                     /* from the metres, in the car's unit */
            long tenths = miles ? (r.left_m * 10 + 804) / 1609 : (r.left_m + 50) / 100;
            add(o, "<p class=\"row\"><span>%s</span><b>%ld.%ld %s</b></p>", t->distance_left, tenths / 10, tenths % 10,
                miles ? "mi" : "km");
        }
        add(o, "</section>\n");
    }
    if (has_phone) {
        add(o, "<section class=\"card\"><p class=\"sub\">iPhone</p>");
        if (ph.battery >= 0)
            add(o, "<p class=\"row\"><span>%s</span><b>%d %%%s%s</b></p>", t->battery, ph.battery,
                ph.charging == 1 || ph.charging == 2 ? " \xc2\xb7 " : "",
                ph.charging == 1 ? t->charging : ph.charging == 2 ? t->charged : "");
        if (ph.signal >= 0 || ph.carrier[0]) {
            add(o, "<p class=\"row\"><span>%s</span><b>", t->signal);
            add_escaped(o, ph.carrier);
            if (ph.signal >= 0)
                add(o, "%s%d/5", ph.carrier[0] ? " \xc2\xb7 " : "", ph.signal);
            add(o, "</b></p>");
        }
        add(o, "</section>\n");
    }
}

size_t cp_carstatus_page(char *buf, size_t cap, const struct tm *now)
{
    struct out o;
    const struct texts *t;
    int v[CP_CAR_VALUES], lat, lon, located, top, lid, most, percent, miles;
    const char *far;
    char s[32], la[16], lo[16];

    pthread_mutex_lock(&g_lock);
    memcpy(v, g_value, sizeof(v));
    lat = g_lat;
    lon = g_lon;
    located = g_located;
    most = g_fuel_most;
    g_fuel_most = v[CP_CAR_FUEL] > 0 ? v[CP_CAR_FUEL] : 0;
    pthread_mutex_unlock(&g_lock);
    percent = fuel_percent(v[CP_CAR_FUEL], most);
    miles = v[CP_CAR_UNIT_DISTANCE] == 2;
    far = miles ? "mi" : "km";

    t = &kTexts[v[CP_CAR_LANG] < LANGS ? v[CP_CAR_LANG] : 0];
    /* A top: coded, or the car tells one's position. One of the two open: open. Closed only if all there is is known. */
    top = v[CP_CAR_HAS_TOP] == 1 || (v[CP_CAR_HAS_TOP] < 0 && v[CP_CAR_TOP] >= 0);
    if (v[CP_CAR_TRUNK] == CP_CAR_OPEN || (top && v[CP_CAR_TOP] == CP_CAR_OPEN))
        lid = CP_CAR_OPEN;
    else
        lid = v[CP_CAR_TRUNK] < 0 || (top && v[CP_CAR_TOP] < 0) ? -1 : CP_CAR_CLOSED;

    if (!cap)
        return 0;
    o.b = buf;
    o.n = 0;
    o.cap = cap;
    buf[0] = 0;
    add(&o, "<!DOCTYPE html>\n<html lang=\"%s\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1, viewport-fit=cover\">"
            "<meta name=\"color-scheme\" content=\"light dark\"><title>BMW Status</title><style>\n", t->code);
    add(&o, "%s", kStyle);
    s[0] = 0;
    if (now)
        strftime(s, sizeof(s), t->date, now);
    add(&o, "</style></head><body><main><h1>BMW Status</h1><p class=\"sub\">%s %s</p>\n", t->as_of, s);
    number(s, sizeof(s), distance(v[CP_CAR_RANGE], miles), t->thousands);
    add(&o, "<section class=\"card\"><p class=\"sub\">%s</p><p class=\"big\">%s <small>%s</small></p>", t->range, s, far);
    if (percent >= 0)
        add(&o, "<div class=\"bar\"><i style=\"width:%d%%\"></i></div>", percent);
    volume(s, sizeof(s), v[CP_CAR_FUEL], v[CP_CAR_UNIT_FUEL], t->thousands);
    add(&o, "<p class=\"sub\">%s: %s %s</p></section>\n", t->fuel, s,
        v[CP_CAR_UNIT_FUEL] == 2 || v[CP_CAR_UNIT_FUEL] == 3 ? "gal" : "l");
    add(&o, "<section class=\"card\"><p class=\"row\"><span>%s</span><b%s>%s</b></p>",
        top ? t->trunk_top : t->trunk, lid == CP_CAR_OPEN ? " class=\"open\"" : "",
        lid == CP_CAR_OPEN ? t->open : lid == CP_CAR_CLOSED ? t->closed : "\xe2\x80\x93");
    number(s, sizeof(s), distance(v[CP_CAR_MILEAGE], miles), t->thousands);
    add(&o, "<p class=\"row\"><span>%s</span><b>%s %s</b></p>", t->mileage, s, far);
    if (located) {
        degrees(la, sizeof(la), lat);
        degrees(lo, sizeof(lo), lon);
        add(&o, "<p class=\"row\"><span>%s</span><b>%s, %s</b></p></section>\n", t->location, la, lo);
        add(&o, "<a class=\"map\" href=\"https://maps.apple.com/?ll=%s,%s&amp;q=%s,%s\">%s</a>", la, lo, la, lo, t->map);
    } else {
        add(&o, "<p class=\"row\"><span>%s</span><b>\xe2\x80\x93</b></p></section>", t->location);
    }
    phone_cards(&o, &kPhoneTexts[v[CP_CAR_LANG] < LANGS ? v[CP_CAR_LANG] : 0], now, miles);
    /* HmiMain's CarData signals, where the plugin reads them (plugin/cpl_hmi_car.inc, car_more): the car's own numbers, and in English
     * only, until they have been read in a car. Nothing of it is shown where nothing has come. */
    {
        static const struct {
            enum cp_car_value what;
            const char *name;
        } kRaw[] = {
            {CP_CAR_DOOR_DRIVER, "Door, driver"},
            {CP_CAR_DOOR_PASSENGER, "Door, passenger"},
            {CP_CAR_WIN_DF_POS, "Window front, driver: position"},
            {CP_CAR_WIN_DF, "Window front, driver: status"},
            {CP_CAR_WIN_PF_POS, "Window front, passenger: position"},
            {CP_CAR_WIN_PF, "Window front, passenger: status"},
            {CP_CAR_WIN_DR, "Window rear, driver: status"},
            {CP_CAR_WIN_PR, "Window rear, passenger: status"},
            {CP_CAR_BATTERY, "Battery"},
            {CP_CAR_PARKING_BRAKE, "Parking brake"},
            {CP_CAR_ENGINE, "Engine status"},
            {CP_CAR_RESERVE, "Fuel reserve"},
        };
        size_t i;
        int any = 0;
        for (i = 0; i < sizeof(kRaw) / sizeof(kRaw[0]); i++) {
            if (v[kRaw[i].what] < 0)
                continue;
            if (!any)
                add(&o, "<section class=\"card\"><p class=\"sub\">CarData (the car's own numbers)</p>");
            any = 1;
            add(&o, "<p class=\"row\"><span>%s</span><b>%d</b></p>", kRaw[i].name, v[kRaw[i].what]);
        }
        if (v[CP_CAR_TYRES] >= 0) {
            if (!any)
                add(&o, "<section class=\"card\"><p class=\"sub\">CarData</p>");
            any = 1;
            add(&o, "<p class=\"row\"><span>Tyre pressure</span><b%s>%s</b></p>",
                v[CP_CAR_TYRES] ? " class=\"open\"" : "", v[CP_CAR_TYRES] ? "Warning" : "OK");
        }
        if (any)
            add(&o, "</section>\n");
    }
    {
        int i, any = 0;
        pthread_mutex_lock(&g_lock);
        for (i = 1; i < CP_CDS_MAX && !any; i++)
            any = g_cds[i].text[0] != 0;
        pthread_mutex_unlock(&g_lock);
        if (any)
            add(&o, "<a class=\"map\" href=\"/cardata\">CarData</a>");
    }
    add(&o, "</main></body></html>\n");
    return o.n;
}
