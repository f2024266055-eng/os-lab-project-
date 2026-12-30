/* The optional comparison operation is reserved. Run replacement once per
 * frame count to compare measured results. */
#include "memlab.h"

static int not_yet(const char *what, MlErr *e)
{
    err_set(e, "not_implemented", "%s is not part of this build yet", what);
    return -1;
}
int op_compare(const JVal *r, SB *o, MlErr *e) { (void)r; (void)o; return not_yet("comparison", e); }
