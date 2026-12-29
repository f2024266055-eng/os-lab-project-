/* stubs.c - placeholders for the parts owned by other team members.
 * Replace each stub with the real module (alloc.c, paging.c, compare in
 * the JSON-interface module) when it is merged. */
#include "memlab.h"

static int not_yet(const char *what, MlErr *e)
{
    err_set(e, "not_implemented", "%s is not part of this build yet", what);
    return -1;
}
int op_alloc(const JVal *r, SB *o, MlErr *e)   { (void)r; (void)o; return not_yet("allocation", e); }
int op_paging(const JVal *r, SB *o, MlErr *e)  { (void)r; (void)o; return not_yet("address translation", e); }
int op_compare(const JVal *r, SB *o, MlErr *e) { (void)r; (void)o; return not_yet("comparison", e); }
