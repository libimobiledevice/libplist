/*
 * clone_test++.cpp
 *
 * Tests that copies of nested PList::Array and PList::Dictionary nodes
 * are detached from the container of the original node, so that they
 * own (and free) their own plist_t tree.
 */

#include "plist/plist++.h"
#include <cstdio>

static int check_detached(const char* what, PList::Node* clone)
{
    if (clone->GetParent() != NULL) {
        printf("FAIL: %s copy still has the parent of the original\n", what);
        delete clone;
        return 1;
    }
    delete clone;
    printf("PASS: %s copy is detached\n", what);
    return 0;
}

int main(void)
{
    int err = 0;

    PList::Array root;
    PList::Array nested_array;
    nested_array.Append(PList::String("value"));
    root.Append(nested_array);

    PList::Dictionary nested_dict;
    nested_dict.Set("key", PList::String("value"));
    root.Append(nested_dict);

    PList::Array* arr = static_cast<PList::Array*>(root[0]);
    PList::Dictionary* dict = static_cast<PList::Dictionary*>(root[1]);

    err += check_detached("Array::Clone()", arr->Clone());
    err += check_detached("Dictionary::Clone()", dict->Clone());
    err += check_detached("Array copy constructor", new PList::Array(*arr));
    err += check_detached("Dictionary copy constructor", new PList::Dictionary(*dict));

    return (err > 0) ? 1 : 0;
}
