#include "plist_util.h"

#include <datetime.h>

int check_datetime(PyObject* ob) {
    if(ob){
        PyDateTime_IMPORT;
        return PyDateTime_Check(ob);
    }
    return 0;
}
