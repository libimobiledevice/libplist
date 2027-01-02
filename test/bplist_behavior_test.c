/*
 * bplist_behavior_test.c
 *
 * Tests binary plist parser behavior around the object data area:
 *
 * 1) Arrays and dictionaries are parsed correctly for different
 *    object reference sizes, including sizes that are not a power of 2.
 *
 * 2) Objects whose data extends beyond the object data area, i.e.
 *    into the offset table, must cause parsing to fail. This covers
 *    strings, extended size markers, array references and dictionary
 *    key/value references.
 *
 * The binary plists are assembled in memory with a minimal writer so
 * each test case only has to specify the object bytes.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>

#include "plist/plist.h"

#define MAX_BPLIST_SIZE 256

static void put_be64(uint8_t *p, uint64_t v)
{
    int i;
    for (i = 7; i >= 0; i--) {
        p[i] = (uint8_t)(v & 0xFF);
        v >>= 8;
    }
}

/*
 * Assemble a binary plist from the given object bytes. offsets[] holds the
 * start of each object relative to the beginning of objs. A 1 byte offset
 * table is placed directly after the objects, followed by the trailer.
 */
static uint32_t build_bplist(uint8_t *out, const uint8_t *objs, size_t objs_len, const uint8_t *offsets, size_t num_objects, uint8_t ref_size, uint64_t root)
{
    size_t len = 0;
    size_t i;
    memcpy(out, "bplist00", 8);
    len = 8;
    memcpy(out + len, objs, objs_len);
    len += objs_len;
    size_t offset_table_offset = len;
    for (i = 0; i < num_objects; i++) {
        out[len++] = (uint8_t)(8 + offsets[i]);
    }
    memset(out + len, 0, 6);
    out[len + 6] = 1; /* offset size */
    out[len + 7] = ref_size;
    put_be64(out + len + 8, num_objects);
    put_be64(out + len + 16, root);
    put_be64(out + len + 24, offset_table_offset);
    len += 32;
    return (uint32_t)len;
}

static int check_int_item(plist_t item, uint64_t expected, const char *name)
{
    uint64_t val = 0;
    if (plist_get_node_type(item) != PLIST_INT) {
        fprintf(stderr, "%s: expected PLIST_INT item\n", name);
        return 0;
    }
    plist_get_uint_val(item, &val);
    if (val != expected) {
        fprintf(stderr, "%s: expected %" PRIu64 ", got %" PRIu64 "\n", name, expected, val);
        return 0;
    }
    return 1;
}

static int test_array_ref_sizes(void)
{
    /* [ 1, 2 ] with 1 byte object references */
    const uint8_t objs1[] = { 0xA2, 0x01, 0x02, 0x10, 0x01, 0x10, 0x02 };
    const uint8_t offs1[] = { 0, 3, 5 };
    /* [ 1, 2 ] with 3 byte object references */
    const uint8_t objs3[] = { 0xA2, 0x00, 0x00, 0x01, 0x00, 0x00, 0x02, 0x10, 0x01, 0x10, 0x02 };
    const uint8_t offs3[] = { 0, 7, 9 };
    struct {
        const uint8_t *objs;
        size_t objs_len;
        const uint8_t *offs;
        uint8_t ref_size;
    } cases[] = {
        { objs1, sizeof(objs1), offs1, 1 },
        { objs3, sizeof(objs3), offs3, 3 },
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint8_t buf[MAX_BPLIST_SIZE];
        uint32_t len = build_bplist(buf, cases[i].objs, cases[i].objs_len, cases[i].offs, 3, cases[i].ref_size, 0);
        plist_t root = NULL;
        plist_err_t err = plist_from_bin((const char*)buf, len, &root);
        if (err != PLIST_ERR_SUCCESS || !root) {
            fprintf(stderr, "array ref_size %u: plist_from_bin failed (err=%d)\n", cases[i].ref_size, err);
            plist_free(root);
            return 0;
        }
        if (plist_get_node_type(root) != PLIST_ARRAY || plist_array_get_size(root) != 2) {
            fprintf(stderr, "array ref_size %u: expected array with 2 items\n", cases[i].ref_size);
            plist_free(root);
            return 0;
        }
        if (!check_int_item(plist_array_get_item(root, 0), 1, "array item 0") ||
            !check_int_item(plist_array_get_item(root, 1), 2, "array item 1")) {
            plist_free(root);
            return 0;
        }
        plist_free(root);
    }
    return 1;
}

static int test_dict_ref_size(void)
{
    /* { "a": 5 } with 2 byte object references */
    const uint8_t objs[] = { 0xD1, 0x00, 0x01, 0x00, 0x02, 0x51, 'a', 0x10, 0x05 };
    const uint8_t offs[] = { 0, 5, 7 };
    uint8_t buf[MAX_BPLIST_SIZE];
    uint32_t len = build_bplist(buf, objs, sizeof(objs), offs, 3, 2, 0);
    plist_t root = NULL;
    plist_err_t err = plist_from_bin((const char*)buf, len, &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "dict ref_size 2: plist_from_bin failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }
    if (plist_get_node_type(root) != PLIST_DICT || plist_dict_get_size(root) != 1) {
        fprintf(stderr, "dict ref_size 2: expected dict with 1 entry\n");
        plist_free(root);
        return 0;
    }
    if (!check_int_item(plist_dict_get_item(root, "a"), 5, "dict value")) {
        plist_free(root);
        return 0;
    }
    plist_free(root);
    return 1;
}

static int expect_rejected(const uint8_t *objs, size_t objs_len, const uint8_t *offs, size_t num_objects, uint64_t root_index, const char *name)
{
    uint8_t buf[MAX_BPLIST_SIZE];
    uint32_t len = build_bplist(buf, objs, objs_len, offs, num_objects, 1, root_index);
    plist_t root = NULL;
    plist_err_t err = plist_from_bin((const char*)buf, len, &root);
    if (err == PLIST_ERR_SUCCESS || root != NULL) {
        fprintf(stderr, "%s: expected failure, got err=%d root=%p\n", name, err, (void*)root);
        plist_free(root);
        return 0;
    }
    return 1;
}

static int test_data_beyond_object_area_is_rejected(void)
{
    int ok = 1;

    /* string claims 5 bytes, only 2 are present before the offset table */
    const uint8_t str_objs[] = { 0x55, 'a', 'b' };
    const uint8_t str_offs[] = { 0 };
    ok &= expect_rejected(str_objs, sizeof(str_objs), str_offs, 1, 0, "truncated string");

    /* extended size marker, but no size integer before the offset table */
    const uint8_t ext_objs[] = { 0x5F };
    const uint8_t ext_offs[] = { 0 };
    ok &= expect_rejected(ext_objs, sizeof(ext_objs), ext_offs, 1, 0, "missing size integer");

    /* array claims 3 references, only 2 are present before the offset table */
    const uint8_t arr_objs[] = { 0x10, 0x01, 0x10, 0x02, 0xA3, 0x00, 0x01 };
    const uint8_t arr_offs[] = { 0, 2, 4 };
    ok &= expect_rejected(arr_objs, sizeof(arr_objs), arr_offs, 3, 2, "truncated array references");

    /* dict has its key reference, but the value reference is missing */
    const uint8_t dict_objs[] = { 0x51, 'a', 0x10, 0x05, 0xD1, 0x00 };
    const uint8_t dict_offs[] = { 0, 2, 4 };
    ok &= expect_rejected(dict_objs, sizeof(dict_objs), dict_offs, 3, 2, "truncated dict references");

    return ok;
}

/*
 * An array of N references to one shared S-byte string must not copy
 * N*S payload bytes: with N and S each about half the input size this
 * is quadratic memory amplification. Moderate sharing stays valid.
 */
static uint8_t *build_shared_payload_bplist(uint8_t marker, uint32_t nrefs, uint32_t count, uint32_t payload_len, uint32_t *out_len)
{
    size_t obj0_len = 6 + nrefs;
    size_t obj1_len = 6 + payload_len;
    size_t oto = 8 + obj0_len + obj1_len;
    size_t total = oto + 8 + 32;
    uint8_t *buf = malloc(total);
    uint8_t *w = buf;
    uint32_t offs[2];
    int i;
    if (!buf) return NULL;
    memcpy(w, "bplist00", 8); w += 8;
    *w++ = 0xAF; *w++ = 0x12;
    *w++ = (nrefs >> 24) & 0xFF; *w++ = (nrefs >> 16) & 0xFF;
    *w++ = (nrefs >> 8) & 0xFF; *w++ = nrefs & 0xFF;
    memset(w, 0x01, nrefs); w += nrefs;
    *w++ = marker; *w++ = 0x12;
    *w++ = (count >> 24) & 0xFF; *w++ = (count >> 16) & 0xFF;
    *w++ = (count >> 8) & 0xFF; *w++ = count & 0xFF;
    if (marker == 0x6F) {
        /* UTF-16BE 'A' repeated */
        uint32_t i;
        for (i = 0; i < count; i++) { *w++ = 0x00; *w++ = 0x41; }
    } else {
        memset(w, 0x41, payload_len); w += payload_len;
    }
    offs[0] = 8; offs[1] = (uint32_t)(8 + obj0_len);
    for (i = 0; i < 2; i++) {
        *w++ = (offs[i] >> 24) & 0xFF; *w++ = (offs[i] >> 16) & 0xFF;
        *w++ = (offs[i] >> 8) & 0xFF; *w++ = offs[i] & 0xFF;
    }
    memset(w, 0, 6); w[6] = 4; w[7] = 1;
    put_be64(w + 8, 2); put_be64(w + 16, 0); put_be64(w + 24, oto);
    *out_len = (uint32_t)total;
    return buf;
}

static int check_shared_payload(uint8_t marker, uint32_t nrefs, uint32_t count,
                                uint32_t payload_len, plist_err_t expected,
                                const char *label)
{
    uint32_t len = 0;
    plist_t root = NULL;
    plist_err_t err;
    int ok = 1;
    uint8_t *buf = build_shared_payload_bplist(marker, nrefs, count, payload_len, &len);
    if (!buf) return 0;
    err = plist_from_bin((const char *)buf, len, &root);
    if (err != expected) {
        fprintf(stderr, "%s: expected err %d, got %d\n", label, expected, err);
        ok = 0;
    }
    if (expected == PLIST_ERR_SUCCESS && !root) {
        fprintf(stderr, "%s: expected root node\n", label);
        ok = 0;
    }
    plist_free(root);
    free(buf);
    return ok;
}

static int test_shared_string_expansion(void)
{
    int ok = 1;
    /* Moderate sharing stays valid for every payload type. */
    ok &= check_shared_payload(0x5F, 100, 1000, 1000, PLIST_ERR_SUCCESS, "shared string small");
    ok &= check_shared_payload(0x4F, 100, 1000, 1000, PLIST_ERR_SUCCESS, "shared data small");
    ok &= check_shared_payload(0x6F, 100, 1000, 2000, PLIST_ERR_SUCCESS, "shared unicode small");
    /* Quadratic expansion is rejected with PLIST_ERR_PARSE for each type. */
    ok &= check_shared_payload(0x5F, 5000, 5000, 5000, PLIST_ERR_PARSE, "shared string expansion");
    ok &= check_shared_payload(0x4F, 5000, 5000, 5000, PLIST_ERR_PARSE, "shared data expansion");
    ok &= check_shared_payload(0x6F, 5000, 5000, 10000, PLIST_ERR_PARSE, "shared unicode expansion");
    /*
     * Boundary: a ~100KB file whose 100KB string is referenced 100 times
     * copies ~10MB, within the budget (16x input + 16MB), and stays valid;
     * 200 references (~20MB copied) exceed it and are rejected. This pins
     * the intended trade-off for legitimately shared large objects.
     */
    ok &= check_shared_payload(0x5F, 100, 100000, 100000, PLIST_ERR_SUCCESS, "shared string boundary ok");
    ok &= check_shared_payload(0x5F, 200, 100000, 100000, PLIST_ERR_PARSE, "shared string boundary over");
    return ok;
}

/*
 * Equal data nodes must hash equally, otherwise a growing hash table can
 * place them in different buckets and the writer fails to find the first
 * one when writing the second.
 */
static int test_equal_data_nodes_written(void)
{
    const uint32_t count = 20000;
    plist_t array = plist_new_array();
    plist_t parsed = NULL;
    char *bin = NULL;
    uint32_t length = 0;
    uint32_t i;
    int ok = 1;

    for (i = 0; i < count; i++) {
        plist_array_append_item(array, plist_new_int(i));
        plist_array_append_item(array, plist_new_data("abcd", 4));
    }
    if (plist_to_bin(array, &bin, &length) != PLIST_ERR_SUCCESS) {
        fprintf(stderr, "equal data nodes: plist_to_bin failed\n");
        ok = 0;
    } else if (plist_from_bin(bin, length, &parsed) != PLIST_ERR_SUCCESS
            || plist_array_get_size(parsed) != 2 * count) {
        fprintf(stderr, "equal data nodes: round trip failed\n");
        ok = 0;
    } else {
        for (i = 0; i < count; i++) {
            char *val = NULL;
            uint64_t len = 0;
            plist_get_data_val(plist_array_get_item(parsed, 2 * i + 1), &val, &len);
            if (len != 4 || memcmp(val, "abcd", 4) != 0) {
                fprintf(stderr, "equal data nodes: wrong value at %u\n", i);
                ok = 0;
            }
            plist_mem_free(val);
            if (!ok) break;
        }
    }
    plist_mem_free(bin);
    plist_free(parsed);
    plist_free(array);
    return ok;
}

/*
 * Equal strings with an embedded NUL must be compared by length, not with
 * strcmp(), so their hashes agree with the comparison. Also check that
 * binary parsing and copying keep the full string length.
 */
static int test_equal_strings_with_nul_written(void)
{
    const uint32_t count = 5000;
    size_t cap = (size_t)count * 24 + 32;
    char *json = (char*)malloc(cap);
    char *p = json;
    plist_t array = NULL;
    plist_t parsed = NULL;
    char *bin = NULL;
    uint32_t length = 0;
    uint32_t i;
    int ok = 1;

    if (!json) {
        return 0;
    }
    *p++ = '[';
    for (i = 0; i < count; i++) {
        if (i) {
            *p++ = ',';
        }
        p += sprintf(p, "\"a\\u0000X%u\"", i);
    }
    *p++ = ']';
    *p = '\0';

    if (plist_from_json(json, (uint32_t)strlen(json), &array) != PLIST_ERR_SUCCESS || !array) {
        fprintf(stderr, "nul strings: plist_from_json failed\n");
        ok = 0;
    } else if (plist_to_bin(array, &bin, &length) != PLIST_ERR_SUCCESS || !bin) {
        fprintf(stderr, "nul strings: plist_to_bin failed\n");
        ok = 0;
    } else if (plist_from_bin(bin, length, &parsed) != PLIST_ERR_SUCCESS
            || plist_array_get_size(parsed) != count) {
        fprintf(stderr, "nul strings: round trip failed\n");
        ok = 0;
    } else {
        static const char expected[] = "a\0X0";
        plist_t item = plist_array_get_item(parsed, 0);
        plist_t copy = NULL;
        char *val = NULL;
        const char *str = NULL;
        uint64_t len = 0;

        str = plist_get_string_ptr(item, &len);
        if (!str || len != sizeof(expected) - 1 || memcmp(str, expected, len) != 0) {
            fprintf(stderr, "nul strings: wrong value after round trip\n");
            ok = 0;
        }
        copy = plist_copy(item);
        str = copy ? plist_get_string_ptr(copy, &len) : NULL;
        if (!str || len != sizeof(expected) - 1 || memcmp(str, expected, len) != 0) {
            fprintf(stderr, "nul strings: copy lost data\n");
            ok = 0;
        }
        plist_free(copy);
        plist_get_string_val(item, &val);
        if (!val || strcmp(val, "a") != 0) {
            fprintf(stderr, "nul strings: string value getter failed\n");
            ok = 0;
        }
        plist_mem_free(val);
    }

    free(json);
    plist_mem_free(bin);
    plist_free(parsed);
    plist_free(array);
    return ok;
}

/*
 * A binary dictionary key with a trailing NUL byte must stay reachable
 * through plist_dict_get_item().
 */
static int test_dict_key_with_nul_lookup(void)
{
    uint8_t data[] = {
        'b','p','l','i','s','t','0','0',
        0xD1, 0x01, 0x02,
        0x54, 'k','e','y',0,
        0x55, 'v','a','l','u','e',
        0x08, 0x0B, 0x10,
        0,0,0,0,0,0, 1, 1,
        0,0,0,0,0,0,0,3,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,22
    };
    plist_t dict = NULL;
    int ok = 1;

    if (plist_from_bin((const char*)data, sizeof(data), &dict) != PLIST_ERR_SUCCESS || !dict) {
        fprintf(stderr, "nul key: plist_from_bin failed\n");
        return 0;
    }
    if (!plist_dict_get_item(dict, "key")) {
        fprintf(stderr, "nul key: lookup failed\n");
        ok = 0;
    }
    plist_free(dict);
    return ok;
}

/*
 * A string or key that is not valid UTF-8 must not be silently truncated
 * when written as a binary plist: two distinct keys that differ only
 * after the invalid byte would collapse to the same key in the output.
 * Valid non-ASCII UTF-8 must still round-trip.
 */
static int test_invalid_utf8_string_write_rejected(void)
{
    plist_t dict = plist_new_dict();
    char *bin = NULL;
    uint32_t len = 0;
    int ok = 1;

    plist_dict_set_item(dict, "admin\xff" "X", plist_new_string("first"));
    plist_dict_set_item(dict, "admin\xff" "Y", plist_new_string("second"));
    if (plist_to_bin(dict, &bin, &len) == PLIST_ERR_SUCCESS) {
        fprintf(stderr, "invalid utf8: plist_to_bin unexpectedly succeeded\n");
        ok = 0;
    }
    plist_mem_free(bin);
    plist_free(dict);

    dict = plist_new_dict();
    plist_dict_set_item(dict, "key", plist_new_string("caf\xc3\xa9 \xe2\x82\xac"));
    bin = NULL;
    len = 0;
    if (plist_to_bin(dict, &bin, &len) != PLIST_ERR_SUCCESS || !bin) {
        fprintf(stderr, "invalid utf8: valid UTF-8 write failed\n");
        ok = 0;
    } else {
        plist_t parsed = NULL;
        if (plist_from_bin(bin, len, &parsed) != PLIST_ERR_SUCCESS || !parsed) {
            fprintf(stderr, "invalid utf8: valid UTF-8 round-trip parse failed\n");
            ok = 0;
        } else {
            char *val = NULL;
            plist_get_string_val(plist_dict_get_item(parsed, "key"), &val);
            if (!val || strcmp(val, "caf\xc3\xa9 \xe2\x82\xac") != 0) {
                fprintf(stderr, "invalid utf8: valid UTF-8 value changed\n");
                ok = 0;
            }
            plist_mem_free(val);
            plist_free(parsed);
        }
    }
    plist_mem_free(bin);
    plist_free(dict);
    return ok;
}

static int test_dict_duplicate_key_keeps_first(void)
{
    /* { "A": 1, "A": 2 }, both keys referencing one string object */
    const uint8_t shared[] = { 0xD2, 0x01, 0x01, 0x02, 0x03, 0x51, 'A', 0x10, 0x01, 0x10, 0x02 };
    const uint8_t shared_offs[] = { 0, 5, 7, 9 };
    /* the same with a separate string object for each key */
    const uint8_t separate[] = { 0xD2, 0x01, 0x02, 0x03, 0x04, 0x51, 'A', 0x51, 'A', 0x10, 0x01, 0x10, 0x02 };
    const uint8_t separate_offs[] = { 0, 5, 7, 9, 11 };
    /* the second value is an 8 byte integer with only one byte */
    const uint8_t invalid[] = { 0xD2, 0x01, 0x01, 0x02, 0x03, 0x51, 'A', 0x10, 0x01, 0x13, 0x02 };
    const struct {
        const uint8_t *objs;
        size_t objs_len;
        const uint8_t *offs;
        size_t num_objects;
        const char *name;
    } cases[] = {
        { shared, sizeof(shared), shared_offs, 4, "duplicate key, shared string" },
        { separate, sizeof(separate), separate_offs, 5, "duplicate key, separate strings" },
    };
    size_t i;
    int ok = 1;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint8_t buf[MAX_BPLIST_SIZE];
        uint32_t len = build_bplist(buf, cases[i].objs, cases[i].objs_len, cases[i].offs, cases[i].num_objects, 1, 0);
        plist_t root = NULL;
        if (plist_from_bin((const char*)buf, len, &root) != PLIST_ERR_SUCCESS || !root) {
            fprintf(stderr, "%s: plist_from_bin failed\n", cases[i].name);
            ok = 0;
            continue;
        }
        if (plist_get_node_type(root) != PLIST_DICT || plist_dict_get_size(root) != 1) {
            fprintf(stderr, "%s: expected dict with 1 entry\n", cases[i].name);
            ok = 0;
        } else {
            ok &= check_int_item(plist_dict_get_item(root, "A"), 1, cases[i].name);
        }
        plist_free(root);
    }

    ok &= expect_rejected(invalid, sizeof(invalid), shared_offs, 4, 0, "duplicate key, invalid ignored value");
    return ok;
}

int main(void)
{
    int ok = 1;

    ok &= test_array_ref_sizes();
    ok &= test_dict_ref_size();
    ok &= test_data_beyond_object_area_is_rejected();
    ok &= test_shared_string_expansion();
    ok &= test_equal_data_nodes_written();
    ok &= test_equal_strings_with_nul_written();
    ok &= test_dict_key_with_nul_lookup();
    ok &= test_invalid_utf8_string_write_rejected();

    ok &= test_dict_duplicate_key_keeps_first();

    return ok ? 0 : 1;
}
