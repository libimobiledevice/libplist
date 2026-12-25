/*
 * xml_behavior_test.c
 *
 * Tests XML parser behavior for correctness and specification compliance:
 *
 * 1) A <plist> element must contain exactly one root value node.
 *    Any additional value nodes after the first root object must
 *    cause parsing to fail.
 *
 * 2) Dictionaries of the form:
 *        <dict>
 *          <key>CF$UID</key>
 *          <integer>...</integer>
 *        </dict>
 *    must be converted to PLIST_UID nodes during XML parsing,
 *    including when they appear nested inside other containers.
 *
 * These tests ensure proper root handling and UID node conversion
 * when parsing XML property lists.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>

#include "plist/plist.h"

static int test_nested_cfuid_converts_to_uid(void)
{
    const char *xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
        "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">"
        "<plist version=\"1.0\">"
        "  <dict>"
        "    <key>obj</key>"
        "    <dict>"
        "      <key>CF$UID</key>"
        "      <integer>7</integer>"
        "    </dict>"
        "  </dict>"
        "</plist>";

    plist_t root = NULL;
    plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "nested CF$UID: plist_from_xml failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }

    if (plist_get_node_type(root) != PLIST_DICT) {
        fprintf(stderr, "nested CF$UID: root is not dict\n");
        plist_free(root);
        return 0;
    }

    plist_t obj = plist_dict_get_item(root, "obj");
    if (!obj) {
        fprintf(stderr, "nested CF$UID: missing key 'obj'\n");
        plist_free(root);
        return 0;
    }

    if (plist_get_node_type(obj) != PLIST_UID) {
        fprintf(stderr, "nested CF$UID: expected PLIST_UID, got %d\n",
                plist_get_node_type(obj));
        plist_free(root);
        return 0;
    }

    uint64_t uid = 0;
    plist_get_uid_val(obj, &uid);
    if (uid != 7) {
        fprintf(stderr, "nested CF$UID: expected uid=7, got %" PRIu64 "\n", uid);
        plist_free(root);
        return 0;
    }

    plist_free(root);
    return 1;
}

static int test_extra_root_value_is_rejected(void)
{
    /* Two root values inside <plist> must be rejected */
    const char *xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<plist version=\"1.0\">"
        "  <string>one</string>"
        "  <string>two</string>"
        "</plist>";

    plist_t root = NULL;
    plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &root);

    /* Must fail, and root must be NULL (consistent with other parsers) */
    if (err == PLIST_ERR_SUCCESS || root != NULL) {
        fprintf(stderr, "extra root value: expected failure, got err=%d root=%p\n",
                err, (void*)root);
        plist_free(root);
        return 0;
    }
    return 1;
}

static int test_scalar_then_extra_node_is_rejected(void)
{
    /* Scalar root followed by another node must be rejected */
    const char *xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<plist version=\"1.0\">"
        "  <true/>"
        "  <dict><key>A</key><string>x</string></dict>"
        "</plist>";

    plist_t root = NULL;
    plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &root);

    if (err == PLIST_ERR_SUCCESS || root != NULL) {
        fprintf(stderr, "scalar then extra node: expected failure, got err=%d root=%p\n",
                err, (void*)root);
        plist_free(root);
        return 0;
    }
    return 1;
}

static int test_scalar_with_comment_is_ok(void)
{
    /* Comment after the single root value is not an extra value node */
    const char *xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<plist version=\"1.0\">"
        "  <string>ok</string>"
        "  <!-- trailing comment -->"
        "</plist>";

    plist_t root = NULL;
    plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &root);
    if (err != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "scalar + comment: expected success, got err=%d\n", err);
        plist_free(root);
        return 0;
    }
    if (plist_get_node_type(root) != PLIST_STRING) {
        fprintf(stderr, "scalar + comment: expected root string, got %d\n",
                plist_get_node_type(root));
        plist_free(root);
        return 0;
    }
    plist_free(root);
    return 1;
}

static int test_key_without_value_is_rejected(void)
{
    const char *bodies[] = { "<key/>", "<key>a</key>" };
    char xml[256];
    for (size_t i = 0; i < sizeof(bodies) / sizeof(bodies[0]); i++) {
        snprintf(xml, sizeof(xml),
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<plist version=\"1.0\"><dict>%s</dict></plist>", bodies[i]);
        plist_t root = NULL;
        plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &root);
        if (err == PLIST_ERR_SUCCESS || root != NULL) {
            fprintf(stderr, "key without value: expected failure for %s\n", bodies[i]);
            plist_free(root);
            return 0;
        }
    }
    return 1;
}

static int test_unescape_entities_linear_and_strict(void)
{
    /* Reject invalid/trailing entities and non-digit charref forms */
    const char *bad_xmls[] = {
        "<plist version=\"1.0\"><string>foo&</string></plist>",
        "<plist version=\"1.0\"><string>&</string></plist>",
        "<plist version=\"1.0\"><string>&#+65;</string></plist>",
        "<plist version=\"1.0\"><string>&#-1;</string></plist>",
        "<plist version=\"1.0\"><string>&# 65;</string></plist>",
        "<plist version=\"1.0\"><string>&#x+41;</string></plist>",
        "<plist version=\"1.0\"><string>&#x0x41;</string></plist>",
        "<plist version=\"1.0\"><string>&#0;</string></plist>",
        "<plist version=\"1.0\"><string>&#xD800;</string></plist>",
        "<plist version=\"1.0\"><string>&#x110000;</string></plist>",
    };
    for (size_t i = 0; i < sizeof(bad_xmls) / sizeof(bad_xmls[0]); i++) {
        plist_t root = NULL;
        plist_err_t err = plist_from_xml(bad_xmls[i], (uint32_t)strlen(bad_xmls[i]), &root);
        if (err == PLIST_ERR_SUCCESS || root != NULL) {
            fprintf(stderr, "invalid entity accepted: %s\n", bad_xmls[i]);
            plist_free(root);
            return 0;
        }
    }

    /* Large string with many entities must unescape in linear time with exact output */
    const size_t n = 50000;
    const char *prefix = "<plist version=\"1.0\"><string>";
    const char *suffix = "</string></plist>";
    size_t plen = strlen(prefix);
    size_t slen = strlen(suffix);
    size_t total = plen + n * 5 + slen;
    char *xml = (char *)malloc(total + 1);
    if (!xml) {
        return 0;
    }
    memcpy(xml, prefix, plen);
    for (size_t i = 0; i < n; i++) {
        memcpy(xml + plen + i * 5, "&amp;", 5);
    }
    memcpy(xml + plen + n * 5, suffix, slen + 1);

    plist_t root = NULL;
    plist_err_t err = plist_from_xml(xml, (uint32_t)total, &root);
    free(xml);
    if (err != PLIST_ERR_SUCCESS || !root || plist_get_node_type(root) != PLIST_STRING) {
        fprintf(stderr, "large entities string: parse failed (err=%d)\n", err);
        plist_free(root);
        return 0;
    }

    uint64_t out_len = 0;
    const char *out = plist_get_string_ptr(root, &out_len);
    if (!out || out_len != n) {
        fprintf(stderr, "large entities string: unexpected len %" PRIu64 "\n", out_len);
        plist_free(root);
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        if (out[i] != '&') {
            fprintf(stderr, "large entities string: mismatch at %zu\n", i);
            plist_free(root);
            return 0;
        }
    }
    plist_free(root);
    return 1;
}

int main(void)
{
    int ok = 1;

    ok &= test_nested_cfuid_converts_to_uid();
    ok &= test_extra_root_value_is_rejected();
    ok &= test_scalar_then_extra_node_is_rejected();
    ok &= test_scalar_with_comment_is_ok();
    ok &= test_key_without_value_is_rejected();
    ok &= test_unescape_entities_linear_and_strict();

    return ok ? 0 : 1;
}
