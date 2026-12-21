/*
 * remove_test++.cpp
 *
 * Tests that PList::Dictionary::Remove(Node*) ignores a node that is not a
 * member of the dictionary, even if another dictionary holds the same key.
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

    {
        PList::Dictionary d;
        d.Set("k", PList::String("v"));
        PList::Array other;
        other.Append(PList::String("x"));
        d.Remove(other[0]); /* node from another container */
        err += check("removing a foreign node is ignored", d.size() == 1);
    }
    {
        PList::Dictionary d;
        PList::Dictionary other;
        d.Set("k", PList::String("v"));
        other.Set("k", PList::String("w"));
        d.Remove(other["k"]); /* same key, but owned by another dictionary */
        err += check("removing a foreign node with the same key is ignored",
                     d.size() == 1 && other.size() == 1);
    }
    {
        PList::Dictionary d;
        d.Set("k", PList::String("v"));
        d.Remove(d["k"]); /* normal removal still works */
        err += check("removing a member still works", d.size() == 0);
    }

    return err ? 1 : 0;
}
