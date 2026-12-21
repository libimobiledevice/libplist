/*
 * remove_node_test++.cpp
 *
 * Tests that PList::Array::Remove(Node*) ignores a node that is not a member
 * of the array instead of removing the wrong element and destroying a wrapper
 * owned by another container.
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
        PList::Array a;
        a.Append(PList::String("x"));
        a.Append(PList::String("y"));
        PList::Array other;
        other.Append(PList::String("z"));

        a.Remove(other[0]); /* node from another array */

        err += check("removing a foreign node leaves this array unchanged",
                     a.size() == 2);
        err += check("the other array still owns its node",
                     other.size() == 1 && other[0] != NULL);
    }
    {
        PList::Array a;
        a.Append(PList::String("x"));
        a.Append(PList::String("y"));
        a.Remove(a[0]); /* normal removal still works */
        err += check("removing a member still works", a.size() == 1);
    }

    return err ? 1 : 0;
}
