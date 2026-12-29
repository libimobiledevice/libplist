/*
 * common.c
 * contains some common functions
 *
 * Copyright (c) 2026 Nikias Bassen, All Rights Reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"

/* Get the decimal point of the current locale. This neither switches the
 * locale nor uses localeconv(), so it is thread-safe. */
static size_t get_decimal_point(char *point, size_t size)
{
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%.1f", 1.0);
    size_t len;
    if (n < 3 || (size_t)n >= sizeof(buf)) {
        len = 1;
        point[0] = '.';
    } else {
        len = (size_t)n - 2;
        if (len >= size) {
            len = 1;
            point[0] = '.';
        } else {
            memcpy(point, buf + 1, len);
        }
    }
    point[len] = '\0';
    return len;
}

/* strtod() that always uses '.' as decimal point, independent of the locale */
double plist_strtod(const char *str, char **endptr)
{
    char point[16];
    size_t plen = get_decimal_point(point, sizeof(point));
    if (plen == 1 && point[0] == '.') {
        return strtod(str, endptr);
    }

    size_t len = strlen(str);
    /* the locale's decimal point is not valid in the input, cut off there */
    const char *bad = strstr(str, point);
    size_t cut = bad ? (size_t)(bad - str) : len;
    char *copy = (char*)malloc(cut + plen + 1);
    if (!copy) {
        return strtod(str, endptr);
    }
    const char *dot = memchr(str, '.', cut);
    size_t pos = dot ? (size_t)(dot - str) : cut;
    memcpy(copy, str, pos);
    size_t clen = pos;
    if (dot) {
        memcpy(copy + clen, point, plen);
        clen += plen;
        memcpy(copy + clen, str + pos + 1, cut - pos - 1);
        clen += cut - pos - 1;
    }
    copy[clen] = '\0';

    char *cend = NULL;
    double val = strtod(copy, &cend);
    if (endptr) {
        size_t used = (size_t)(cend - copy);
        if (dot && used > pos) {
            used = (used >= pos + plen) ? used - plen + 1 : pos;
        }
        *endptr = (char*)str + used;
    }
    free(copy);
    return val;
}

size_t dtostr(char *buf, size_t bufsize, double realval)
{
    int slen = 0;
    if (isnan(realval)) {
        slen = snprintf(buf, bufsize, "nan");
    } else if (isinf(realval)) {
        slen = snprintf(buf, bufsize, "%cinfinity", (realval > 0.0) ? '+' : '-');
    } else if (realval == 0.0f) {
        slen = snprintf(buf, bufsize, "0.0");
    } else {
        char tmp[64];
        char point[16];
        slen = snprintf(tmp, sizeof(tmp), "%.*g", 17, realval);
        if (slen < 0 || (size_t)slen >= sizeof(tmp)) {
            return 0;
        }
        size_t len = (size_t)slen;
        size_t plen = get_decimal_point(point, sizeof(point));
        if (!(plen == 1 && point[0] == '.')) {
            /* replace the locale's decimal point by '.' */
            char *p = strstr(tmp, point);
            if (p) {
                *p = '.';
                memmove(p + 1, p + plen, len - (size_t)(p - tmp) - plen + 1);
                len -= plen - 1;
            }
        }
        if (!buf || bufsize == 0) {
            return len;
        }
        if (len >= bufsize) {
            len = bufsize - 1;
        }
        memcpy(buf, tmp, len);
        buf[len] = '\0';
        return len;
    }
    if (slen < 0) {
        return 0;
    }
    return (size_t)slen;
}

/* based on https://stackoverflow.com/a/4143288 */
#define PO10i_LIMIT (INT64_MAX/10)
int num_digits_i(int64_t i)
{
    int n;
    int64_t po10;
    n=1;
    if (i < 0) {
        i = (i == INT64_MIN) ? INT64_MAX : -i;
        n++;
    }
    po10=10;
    while (i>=po10) {
        n++;
        if (po10 > PO10i_LIMIT) break;
        po10*=10;
    }
    return n;
}
#undef PO10i_LIMIT

/* based on https://stackoverflow.com/a/4143288 */
#define PO10u_LIMIT (UINT64_MAX/10)
int num_digits_u(uint64_t i)
{
    int n;
    uint64_t po10;
    n=1;
    po10=10;
    while (i>=po10) {
        n++;
        if (po10 > PO10u_LIMIT) break;
        po10*=10;
    }
    return n;
}
#undef PO10u_LIMIT

int plist_real_to_time64(double realval, Time64_T *timev)
{
    if (!timev || !isfinite(realval)) {
        return -1;
    }

    /* (double)TIME64_MAX rounds up to 2^63 in IEEE-754 double, so reject
     * anything >= (double)TIME64_MAX before casting to Time64_T. */
    if (realval >= (double)TIME64_MAX) {
        return -1;
    }

    if (realval < (double)TIME64_MIN) {
        /* Values below -2^63 have ULP >= 2048 (no fractional part); shift
         * before casting so the conversion to Time64_T stays in range. */
        double shifted = realval + (double)MAC_EPOCH;
        if (shifted < (double)TIME64_MIN) {
            return -1;
        }
        *timev = (Time64_T)shifted;
        return 0;
    }

    Time64_T sec = (Time64_T)realval;
    if (sec > TIME64_MAX - MAC_EPOCH) {
        return -1;
    }

    *timev = sec + MAC_EPOCH;
    return 0;
}
