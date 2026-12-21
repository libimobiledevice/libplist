/*
 * lookup_test++.cpp
 *
 * Tests that looking up a missing key in a PList::Dictionary returns NULL
 * without adding an entry to the dictionary.
 */

#include "plist/plist++.h"
#include <cstdio>

static int check(const char* what, bool ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    return ok ? 0 : 1;
}

int main(void)
{
    int err = 0;

    PList::Dictionary d;
    d.Set("a", PList::String("1"));

    PList::Node* missing = d["missing"];
    err += check("missing key lookup returns NULL", missing == NULL);
    err += check("missing key lookup does not add an entry", d.size() == 1);

    size_t nulls = 0;
    for (PList::Dictionary::iterator it = d.begin(); it != d.end(); ++it)
    {
        if (it->second == NULL)
            nulls++;
    }
    err += check("no NULL entries after a missing lookup", nulls == 0);

    PList::Node* found = d["a"];
    err += check("existing key still resolves",
                 found != NULL && found->GetType() == PLIST_STRING);

    return err ? 1 : 0;
}
