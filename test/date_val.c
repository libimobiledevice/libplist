#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <plist/plist.h>

/* plist_get_date_val must return exactly what plist_set_date_val stored,
 * including dates before the epoch (negative seconds). */

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

static int check(int32_t sec, int32_t usec)
{
	int32_t s = 0, u = 0;
	plist_t d = plist_new_date(0, 0);
	plist_set_date_val(d, sec, usec);
	plist_get_date_val(d, &s, &u);
	plist_free(d);
	if (s != sec || u != usec) {
		printf("set(%d, %d) -> get(%d, %d)\n", sec, usec, s, u);
		return 1;
	}
	return 0;
}

static int build_bplist_date(double d, uint8_t out[50])
{
	uint64_t bits;
	memcpy(&bits, &d, 8);
	memset(out, 0, 50);
	memcpy(out, "bplist00", 8);
	out[8] = 0x33; /* BPLIST_DATE | 3 */
	for (int i = 0; i < 8; i++) {
		out[9 + i] = (uint8_t)((bits >> ((7 - i) * 8)) & 0xFF);
	}
	out[17] = 8;        /* offset_table[0] = 8 */
	out[18 + 6] = 1;    /* offset_size */
	out[18 + 7] = 1;    /* ref_size */
	out[18 + 15] = 1;   /* num_objects = 1 */
	out[18 + 23] = 0;   /* root = 0 */
	out[18 + 31] = 17;  /* offset_table_offset = 17 */
	return 50;
}

static int check_extreme_bplist_dates(void)
{
	const struct {
		const char *name;
		double val;
		plist_err_t expect_xml_err;
		int expect_epoch_fallback;
	} cases[] = {
		{ "pos_overflow", (double)INT64_MAX - 978307200.0, PLIST_ERR_INVALID_ARG, 0 },
		{ "neg_below_min", -9223372037833084928.0, PLIST_ERR_INVALID_ARG, 0 },
		{ "neg_boundary", (double)INT64_MIN - 978307200.0, PLIST_ERR_SUCCESS, 1 },
		{ "huge_gmtime_null", 1e17, PLIST_ERR_SUCCESS, 1 },
	};
	int err = 0;

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		uint8_t bplist[50];
		int blen = build_bplist_date(cases[i].val, bplist);
		plist_t pl = NULL;
		plist_err_t r = plist_from_bin((const char *)bplist, (uint32_t)blen, &pl);
		if (r != PLIST_ERR_SUCCESS || !pl) {
			printf("%s: plist_from_bin failed (%d)\n", cases[i].name, r);
			err |= 1;
			continue;
		}
		char *xml = NULL;
		uint32_t xlen = 0;
		r = plist_to_xml(pl, &xml, &xlen);
		if (r != cases[i].expect_xml_err) {
			printf("%s: plist_to_xml err=%d expected=%d\n", cases[i].name, r, cases[i].expect_xml_err);
			err |= 1;
		} else if (cases[i].expect_epoch_fallback) {
			if (!xml || !strstr(xml, "<date>1970-01-01T00:00:00Z</date>")) {
				printf("%s: missing epoch fallback in xml: %s\n", cases[i].name, xml ? xml : "(null)");
				err |= 1;
			} else {
				plist_t rt = NULL;
				if (plist_from_xml(xml, xlen, &rt) != PLIST_ERR_SUCCESS || !rt) {
					printf("%s: fallback xml failed to re-parse\n", cases[i].name);
					err |= 1;
				}
				plist_free(rt);
			}
		}
		free(xml);
		plist_free(pl);
	}
	return err;
}

int main(int argc, char** argv)
{
	int err = 0;
	int32_t sec, usec;

	err |= check(5, 6);
	err |= check(0, 999999);
	err |= check(-3, 250000);
	err |= check(-1, 1);
	err |= check(1000000000, 123456);
	for (sec = -2; sec <= 2 && !err; sec++) {
		for (usec = 0; usec < 1000000 && !err; usec += 7) {
			err |= check(sec, usec);
		}
	}
	err |= check_extreme_bplist_dates();
	return err;
}
