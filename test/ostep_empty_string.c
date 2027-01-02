/*
 * ostep_empty_string.c
 *
 * An empty string contains no character that forces quotes, so the OpenStep
 * writer used to emit it bare: `key = ;` for a value and `= value;` for a
 * key. Neither can be read back. This checks that empty keys and empty string
 * values survive a write to OpenStep format and a re-parse.
 */

#include <stdio.h>
#include <string.h>
#include <plist/plist.h>

static int failures = 0;

static void expect_string(plist_t node, const char* what, const char* expected)
{
    char* val = NULL;
    if (!node || plist_get_node_type(node) != PLIST_STRING) {
        fprintf(stderr, "%s: expected a string node\n", what);
        failures++;
        return;
    }
    plist_get_string_val(node, &val);
    if (!val || strcmp(val, expected) != 0) {
        fprintf(stderr, "%s: expected \"%s\", got \"%s\"\n", what, expected, val ? val : "(null)");
        failures++;
    }
    plist_mem_free(val);
}

int main(int argc, char** argv)
{
    static const char* xml =
        "<plist><dict>"
        "<key></key><string>empty key</string>"
        "<key>s</key><string></string>"
        "<key>a</key><array><string></string><string>x</string></array>"
        "</dict></plist>";
    plist_t root = NULL;
    plist_t back = NULL;
    plist_t node = NULL;
    char* out = NULL;
    uint32_t olen = 0;
    plist_format_t format = PLIST_FORMAT_NONE;

    (void)argc;
    (void)argv;

    if (plist_from_xml(xml, (uint32_t)strlen(xml), &root) != PLIST_ERR_SUCCESS || !root) {
        fprintf(stderr, "could not parse the input plist\n");
        return 1;
    }
    if (plist_to_openstep(root, &out, &olen, 0) != PLIST_ERR_SUCCESS || !out) {
        fprintf(stderr, "could not write the plist in OpenStep format\n");
        plist_free(root);
        return 1;
    }
    if (plist_from_memory(out, olen, &back, &format) != PLIST_ERR_SUCCESS || !back) {
        fprintf(stderr, "the written OpenStep text does not parse:\n%.*s\n", (int)olen, out);
        failures++;
    } else {
        expect_string(plist_dict_get_item(back, ""), "empty key", "empty key");
        expect_string(plist_dict_get_item(back, "s"), "empty value", "");
        node = plist_dict_get_item(back, "a");
        if (!node || plist_get_node_type(node) != PLIST_ARRAY || plist_array_get_size(node) != 2) {
            fprintf(stderr, "array: expected two items\n");
            failures++;
        } else {
            expect_string(plist_array_get_item(node, 0), "empty array item", "");
            expect_string(plist_array_get_item(node, 1), "array item", "x");
        }
    }

    plist_free(back);
    plist_mem_free(out);
    plist_free(root);

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("all ostep empty string tests passed\n");
    return 0;
}
