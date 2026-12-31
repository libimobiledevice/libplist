/*
 * json_real.c
 *
 * Tests that plist_from_json converts floating point numbers to the same
 * double that a correctly rounded decimal to binary conversion produces, and
 * that a value written by plist_to_json reads back unchanged.
 */

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <plist/plist.h>

static int failures = 0;

static int same_bits(double a, double b)
{
    return memcmp(&a, &b, sizeof(double)) == 0;
}

static void expect_real(const char* json, double expected)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    double val = 0;
    if (err != PLIST_ERR_SUCCESS || !root || plist_get_node_type(root) != PLIST_REAL) {
        fprintf(stderr, "%s: expected real node, err=%d\n", json, (int)err);
        failures++;
    } else {
        plist_get_real_val(root, &val);
        if (!same_bits(val, expected)) {
            fprintf(stderr, "%s: expected %.17g, got %.17g\n", json, expected, val);
            failures++;
        }
    }
    plist_free(root);
}

static void expect_error(const char* json)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    if (err == PLIST_ERR_SUCCESS) {
        fprintf(stderr, "%s: expected error, parsed successfully\n", json);
        failures++;
    }
    plist_free(root);
}

/* like expect_error, but the input sits in an exactly sized heap buffer
 * with no NUL terminator, so a read past the end is caught under ASan */
static void expect_error_exact(const char* json)
{
    size_t len = strlen(json);
    char* buf = (char*)malloc(len);
    plist_t root = NULL;
    plist_err_t err;
    if (!buf) {
        fprintf(stderr, "%s: out of memory\n", json);
        failures++;
        return;
    }
    memcpy(buf, json, len);
    err = plist_from_json(buf, (uint32_t)len, &root);
    if (err == PLIST_ERR_SUCCESS) {
        fprintf(stderr, "%s: expected error, parsed successfully\n", json);
        failures++;
    }
    plist_free(root);
    free(buf);
}

/* write a real with plist_to_json and read it back */
static void expect_roundtrip(double value)
{
    plist_t dict = plist_new_dict();
    plist_t root = plist_new_real(value);
    char* json = NULL;
    uint32_t len = 0;
    plist_t back = NULL;
    plist_t node = NULL;
    double val = 0;
    plist_dict_set_item(dict, "v", root);
    if (plist_to_json(dict, &json, &len, 0) != PLIST_ERR_SUCCESS) {
        fprintf(stderr, "%.17g: could not write json\n", value);
        failures++;
    } else if (plist_from_json(json, len, &back) != PLIST_ERR_SUCCESS || !back || !(node = plist_dict_get_item(back, "v")) || plist_get_node_type(node) != PLIST_REAL) {
        fprintf(stderr, "%.17g: could not read back %s\n", value, json);
        failures++;
    } else {
        plist_get_real_val(node, &val);
        if (!same_bits(val, value)) {
            fprintf(stderr, "%.17g: roundtrip through %s gave %.17g\n", value, json, val);
            failures++;
        }
    }
    plist_free(back);
    free(json);
    plist_free(dict);
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    /* decimals whose nearest double needs more than the first digit */
    expect_real("0.3", 0x1.3333333333333p-2);
    expect_real("0.7", 0x1.6666666666666p-1);
    expect_real("2.675", 0x1.5666666666666p+1);
    expect_real("-0.3", -0x1.3333333333333p-2);
    expect_real("0.10000000000000001", 0x1.999999999999ap-4);

    /* more significant digits than a double has, and long exponents */
    expect_real("1.2345678901234567890e-10", 0x1.0f7bfe5e2538bp-33);
    expect_real("-1.2345678901234567890e-10", -0x1.0f7bfe5e2538bp-33);
    expect_real("1e308", 0x1.1ccf385ebc8a0p+1023);
    expect_real("2.2250738585072014e-308", 0x1p-1022);
    expect_real("5e-324", 0x1p-1074);
    expect_real("1.7976931348623157e308", 0x1.fffffffffffffp+1023);
    expect_real("1e2", 100.0);
    expect_real("1.5e-3", 0.0015);

    /* truncated exponents are rejected, not read past the end of input */
    expect_error_exact("1.1e");
    expect_error_exact("1.1e+");
    expect_error_exact("1.1e-");
    expect_error_exact("1e");

    /* out of range */
    expect_real("1e-400", 0.0);
    expect_error("1e400");

    /* the library's own output has to survive its own parser */
    expect_roundtrip(0.1);
    expect_roundtrip(0.3);
    expect_roundtrip(2.675);
    expect_roundtrip(1e308);
    expect_roundtrip(5e-324);
    expect_roundtrip(-0.1);
    expect_roundtrip(-1.2345678901234568e-10);

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("all json real tests passed\n");
    return 0;
}
