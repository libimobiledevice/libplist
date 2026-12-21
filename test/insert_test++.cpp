/*
 * insert_test++.cpp
 *
 * Tests that PList::Array::Insert refuses an out-of-range position instead
 * of corrupting its element vector, and that valid inserts still work.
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
        a.Append(PList::String("only"));
        a.Insert(PList::String("late"), 2); /* one past the end */
        err += check("Insert beyond end is ignored", a.GetSize() == 1);
    }
    {
        PList::Array a;
        a.Append(PList::String("only"));
        a.Insert(PList::String("far"), 100);
        err += check("Insert far beyond end is ignored", a.GetSize() == 1);
    }
    {
        PList::Array a;
        a.Append(PList::String("a"));
        a.Append(PList::String("c"));
        a.Insert(PList::String("b"), 1);
        err += check("Insert at a valid position still works", a.GetSize() == 3);
        PList::String* s = static_cast<PList::String*>(a[1]);
        err += check("Inserted value is at the requested position",
                     s != NULL && s->GetValue() == "b");
    }
    {
        PList::Array a;
        a.Append(PList::String("a"));
        a.Append(PList::String("b"));
        a.Insert(PList::String("c"), 2); /* pos == size appends */
        err += check("Insert at the end appends", a.GetSize() == 3);
    }
    {
        PList::Array a;
        a.Insert(PList::String("first"), 0); /* insert into an empty array */
        err += check("Insert into an empty array works", a.GetSize() == 1);
    }

    return err ? 1 : 0;
}
