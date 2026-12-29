/*
 * dict_key_rename.c
 *
 * Tests that renaming a dictionary key with plist_set_key_val() keeps the
 * parent dict's key lookup cache in sync. The cache is built once a dict
 * holds more than 500 entries, so a stale entry makes the renamed key
 * invisible to plist_dict_get_item() while it is still part of the
 * document, which lets a following plist_dict_set_item() append a second
 * entry under the same key.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "plist/plist.h"

#define OLD_KEY "k0003"
#define NEW_KEY "renamed"

static plist_t make_dict(unsigned int count)
{
    plist_t dict = plist_new_dict();
    char key[16];
    unsigned int i;
    for (i = 0; i < count; i++) {
        snprintf(key, sizeof(key), "k%04u", i);
        plist_dict_set_item(dict, key, plist_new_string(key));
    }
    return dict;
}

static unsigned int count_keys(plist_t dict, const char *name)
{
    plist_dict_iter iter = NULL;
    unsigned int found = 0;
    plist_dict_new_iter(dict, &iter);
    if (!iter) {
        return 0;
    }
    while (1) {
        char *key = NULL;
        plist_t val = NULL;
        plist_dict_next_item(dict, iter, &key, &val);
        if (!key) {
            break;
        }
        if (strcmp(key, name) == 0) {
            found++;
        }
        free(key);
    }
    free(iter);
    return found;
}

static int check_rename(unsigned int count)
{
    plist_t dict = make_dict(count);
    plist_t item = plist_dict_get_item(dict, OLD_KEY);
    plist_t key_node = plist_dict_item_get_key(item);
    int ok = 1;

    if (!item || !key_node) {
        fprintf(stderr, "%u entries: could not look up '%s'\n", count, OLD_KEY);
        plist_free(dict);
        return 0;
    }

    plist_set_key_val(key_node, NEW_KEY);

    if (plist_dict_get_item(dict, NEW_KEY) != item) {
        fprintf(stderr, "%u entries: '%s' is not reachable under its new name\n", count, OLD_KEY);
        ok = 0;
    }
    if (plist_dict_get_item(dict, OLD_KEY) != NULL) {
        fprintf(stderr, "%u entries: '%s' is still reachable under its old name\n", count, OLD_KEY);
        ok = 0;
    }

    /* assigning the renamed key has to replace it, not add a second entry */
    plist_dict_set_item(dict, NEW_KEY, plist_new_string("replaced"));
    if (plist_dict_get_size(dict) != count) {
        fprintf(stderr, "%u entries: dict now holds %u entries\n", count, plist_dict_get_size(dict));
        ok = 0;
    }
    if (count_keys(dict, NEW_KEY) != 1) {
        fprintf(stderr, "%u entries: %u keys named '%s' in the dict\n", count, count_keys(dict, NEW_KEY), NEW_KEY);
        ok = 0;
    }

    /* and removing it has to take it out of the document, not just the cache */
    plist_dict_remove_item(dict, NEW_KEY);
    if (count_keys(dict, NEW_KEY) != 0) {
        fprintf(stderr, "%u entries: '%s' survived plist_dict_remove_item()\n", count, NEW_KEY);
        ok = 0;
    }

    plist_free(dict);
    return ok;
}

int main(void)
{
    int ok = 1;

    /* below and above the number of entries at which the lookup cache is built */
    ok &= check_rename(10);
    ok &= check_rename(600);

    return ok ? 0 : 1;
}
