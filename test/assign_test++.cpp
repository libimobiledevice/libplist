/*
 * assign_test++.cpp
 *
 * Tests that assigning to a PList::Array or PList::Dictionary replaces its
 * contents, also when the node lives inside another container.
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
        a.Append(PList::String("old"));
        PList::Array src;
        src.Append(PList::String("x"));
        src.Append(PList::String("y"));
        a = src;
        err += check("Array assign (no parent)", a.GetSize() == 2 && a.ToXml() == src.ToXml());
    }
    {
        PList::Dictionary d;
        d.Set("old", PList::String("v"));
        PList::Dictionary src;
        src.Set("k", PList::String("v2"));
        d = src;
        err += check("Dictionary assign (no parent)", d.GetSize() == 1 && d.ToXml() == src.ToXml());
    }
    {
        PList::Array root;
        root.Append(PList::String("first"));
        root.Append(PList::Array());
        root.Append(PList::String("last"));
        PList::Array src;
        src.Append(PList::String("x"));
        PList::Array* in = static_cast<PList::Array*>(root[1]);
        *in = src;

        PList::Array ref;
        ref.Append(PList::String("first"));
        ref.Append(src);
        ref.Append(PList::String("last"));
        err += check("Array assign in array keeps position", root.GetSize() == 3 && root.ToXml() == ref.ToXml());
        err += check("Array assign in array: wrapper in sync", in->GetPlist() == plist_array_get_item(root.GetPlist(), 1) && in->GetSize() == 1);
    }
    {
        PList::Dictionary root;
        root.Set("a", PList::String("1"));
        root.Set("d", PList::Dictionary());
        PList::Dictionary src;
        src.Set("k", PList::String("v"));
        PList::Dictionary* in = static_cast<PList::Dictionary*>(root["d"]);
        *in = src;

        PList::Dictionary ref;
        ref.Set("a", PList::String("1"));
        ref.Set("d", src);
        err += check("Dictionary assign in dictionary", root.GetSize() == 2 && root.ToXml() == ref.ToXml());
        err += check("Dictionary assign in dictionary: wrapper in sync", in->GetPlist() == plist_dict_get_item(root.GetPlist(), "d") && in->GetSize() == 1);
    }

    return (err > 0) ? 1 : 0;
}
