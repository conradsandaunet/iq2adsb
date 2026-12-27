#ifndef JSON_H
#define JSON_H

#include <stdbool.h>
#include <stdio.h>

#include "aircraft.h"

/* Writes the table as dump1090-style JSON:
 *   {"now":..,"aircraft":[{"hex":..,"flight":..,"lat":..,...}]}
 * Fields that are not known yet are left out. `now` must use the same clock
 * as aircraft_update() and gives "seen". `stamp` is written as "now", e.g.
 * Unix time for a live source. Returns false on a write error. */
bool json_write(FILE *f, const aircraft_table_t *t, double now, double stamp);

/* Writes to "<path>.tmp" and renames it to `path`, so that a reader never
 * sees a half-written file. Returns false on error (`path` is untouched). */
bool json_save(const char *path, const aircraft_table_t *t, double now, double stamp);

#endif /* JSON_H */
