/*
 * json_integer.c
 * Test JSON integer range handling in plist_from_json
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <plist/plist.h>

static int failures = 0;

static void expect_uint(const char* json, uint64_t expected)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    uint64_t val = 0;
    if (err != PLIST_ERR_SUCCESS || !root || plist_get_node_type(root) != PLIST_UINT) {
        fprintf(stderr, "%s: expected uint node, err=%d\n", json, (int)err);
        failures++;
    } else {
        plist_get_uint_val(root, &val);
        if (val != expected) {
            fprintf(stderr, "%s: expected %llu, got %llu\n", json,
                    (unsigned long long)expected, (unsigned long long)val);
            failures++;
        }
    }
    plist_free(root);
}

static void expect_int(const char* json, int64_t expected)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    int64_t val = 0;
    if (err != PLIST_ERR_SUCCESS || !root || plist_get_node_type(root) != PLIST_INT) {
        fprintf(stderr, "%s: expected int node, err=%d\n", json, (int)err);
        failures++;
    } else {
        plist_get_int_val(root, &val);
        if (val != expected) {
            fprintf(stderr, "%s: expected %lld, got %lld\n", json,
                    (long long)expected, (long long)val);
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

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    expect_int("9223372036854775807", INT64_MAX);
    expect_uint("9223372036854775808", (uint64_t)INT64_MAX + 1);
    expect_uint("18446744073709551615", UINT64_MAX);
    expect_int("-9223372036854775808", INT64_MIN);
    expect_error("18446744073709551616");
    expect_error("-9223372036854775809");
    expect_error("99999999999999999999999999");

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("all json integer tests passed\n");
    return 0;
}
