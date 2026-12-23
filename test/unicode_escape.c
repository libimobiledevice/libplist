/*
 * unicode_escape.c
 *
 * Tests \uXXXX (JSON) and \UXXXX (OpenStep) escape handling for code
 * points outside the BMP, which are written as a UTF-16 surrogate pair:
 *
 * 1) A high surrogate followed by a low surrogate must decode to the
 *    single code point they encode, as a 4-byte UTF-8 sequence.
 *
 * 2) An unpaired surrogate is not a valid scalar value and must be
 *    rejected, like the XML parser already does for &#xD800;.
 *
 * 3) The decoded string must survive a binary plist round trip.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "plist/plist.h"

/* U+1F600 followed by " tail" */
static const char expected[] = "\xF0\x9F\x98\x80 tail";

static int check_string(const char *label, plist_t root)
{
    plist_t node = plist_dict_get_item(root, "a");
    uint64_t len = 0;
    const char *str = plist_get_string_ptr(node, &len);
    if (!str) {
        fprintf(stderr, "%s: missing string value for key 'a'\n", label);
        return 0;
    }
    if (len != sizeof(expected) - 1 || memcmp(str, expected, len) != 0) {
        uint64_t i;
        fprintf(stderr, "%s: unexpected string value (len=%u):", label, (unsigned)len);
        for (i = 0; i < len; i++) {
            fprintf(stderr, " %02x", (unsigned char)str[i]);
        }
        fprintf(stderr, "\n");
        return 0;
    }
    return 1;
}

static int test_json_surrogate_pair(void)
{
    const char *json = "{\"a\":\"\\ud83d\\ude00 tail\"}";
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "json pair: plist_from_json failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    int ok = check_string("json pair", root);
    plist_free(root);
    return ok;
}

static int test_ostep_surrogate_pair(void)
{
    const char *ostep = "{ a = \"\\UD83D\\UDE00 tail\"; }";
    plist_t root = NULL;
    plist_err_t err = plist_from_openstep(ostep, (uint32_t)strlen(ostep), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "ostep pair: plist_from_openstep failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    int ok = check_string("ostep pair", root);
    plist_free(root);
    return ok;
}

static int test_json_pair_survives_bin_round_trip(void)
{
    const char *json = "{\"a\":\"\\ud83d\\ude00 tail\"}";
    plist_t root = NULL;
    plist_t root2 = NULL;
    char *bin = NULL;
    uint32_t binlen = 0;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "json round trip: plist_from_json failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    err = plist_to_bin(root, &bin, &binlen);
    plist_free(root);
    if (err != PLIST_ERR_SUCCESS || !bin) {
        fprintf(stderr, "json round trip: plist_to_bin failed (err=%d)\n", err);
        free(bin);
        return 0;
    }
    err = plist_from_bin(bin, binlen, &root2);
    free(bin);
    if (err != PLIST_ERR_SUCCESS || !root2) {
        fprintf(stderr, "json round trip: plist_from_bin failed (err=%d)\n", err);
        plist_free(root2);
        return 0;
    }
    int ok = check_string("json round trip", root2);
    plist_free(root2);
    return ok;
}

static int expect_json_rejected(const char *json)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    if (err != PLIST_ERR_PARSE || root) {
        fprintf(stderr, "json: expected %s to be rejected (err=%d, root=%p)\n", json, err, (void*)root);
        plist_free(root);
        return 0;
    }
    return 1;
}

static int expect_ostep_rejected(const char *ostep)
{
    plist_t root = NULL;
    plist_err_t err = plist_from_openstep(ostep, (uint32_t)strlen(ostep), &root);
    if (err != PLIST_ERR_PARSE || root) {
        fprintf(stderr, "ostep: expected %s to be rejected (err=%d, root=%p)\n", ostep, err, (void*)root);
        plist_free(root);
        return 0;
    }
    return 1;
}

static int test_unpaired_surrogates_are_rejected(void)
{
    int ok = 1;

    /* lone low surrogate */
    ok &= expect_json_rejected("{\"a\":\"\\udc00\"}");
    ok &= expect_ostep_rejected("{ a = \"\\UDC00\"; }");

    /* lone high surrogate at the end of the string */
    ok &= expect_json_rejected("{\"a\":\"\\ud83d\"}");
    ok &= expect_ostep_rejected("{ a = \"\\UD83D\"; }");

    /* high surrogate followed by something other than a low surrogate */
    ok &= expect_json_rejected("{\"a\":\"\\ud83d x\"}");
    ok &= expect_json_rejected("{\"a\":\"\\ud83d\\u0041\"}");
    ok &= expect_ostep_rejected("{ a = \"\\UD83D x\"; }");
    ok &= expect_ostep_rejected("{ a = \"\\UD83D\\U0041\"; }");

    /* surrogate escapes in a dictionary key */
    ok &= expect_json_rejected("{\"\\udc00\":1}");

    return ok;
}

static int test_json_escapes_and_non_ascii_invalid(void)
{
    const char *json = "{\"a\":\"\\\"\\\\\\/\\b\\f\\r\\n\\t\\u0041\\u00e9\\u20ac\\u0000x\"}";
    const char exp[] = "\"\\/\b\f\r\n\tA\xC3\xA9\xE2\x82\xAC\0x";
    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)strlen(json), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "json escapes: plist_from_json failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    uint64_t len = 0;
    const char *str = plist_get_string_ptr(plist_dict_get_item(root, "a"), &len);
    int ok = (str != NULL && len == sizeof(exp) - 1 && memcmp(str, exp, len) == 0);
    if (!ok) {
        fprintf(stderr, "json escapes: decoded string mismatch (len=%u)\n", (unsigned)len);
    }
    plist_free(root);

    ok &= expect_json_rejected("{\"a\":\"\\u123\"}");
    ok &= expect_json_rejected("{\"a\":\"\\u123g\"}");
    ok &= expect_json_rejected("{\"a\":\"\\u\x80\x81\x82\x83\"}");
    return ok;
}

static int test_json_large_escaped_string(void)
{
    const size_t count = 100000;
    size_t json_len = 2 + count * 2;
    char *json = (char *)malloc(json_len + 1);
    if (!json) {
        return 0;
    }
    json[0] = '"';
    for (size_t i = 0; i < count; i++) {
        json[1 + i * 2] = '\\';
        json[2 + i * 2] = 'n';
    }
    json[json_len - 1] = '"';
    json[json_len] = '\0';

    plist_t root = NULL;
    plist_err_t err = plist_from_json(json, (uint32_t)json_len, &root);
    free(json);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "json large escaped: plist_from_json failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    uint64_t len = 0;
    const char *str = plist_get_string_ptr(root, &len);
    int ok = (str != NULL && len == count);
    for (size_t i = 0; ok && i < count; i++) {
        if (str[i] != '\n') {
            ok = 0;
        }
    }
    if (!ok) {
        fprintf(stderr, "json large escaped: content mismatch (len=%u)\n", (unsigned)len);
    }
    plist_free(root);
    return ok;
}

int main(void)
{
    int ok = 1;

    ok &= test_json_surrogate_pair();
    ok &= test_ostep_surrogate_pair();
    ok &= test_json_pair_survives_bin_round_trip();
    ok &= test_unpaired_surrogates_are_rejected();
    ok &= test_json_escapes_and_non_ascii_invalid();
    ok &= test_json_large_escaped_string();

    return ok ? 0 : 1;
}
