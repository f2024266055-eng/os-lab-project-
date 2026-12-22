/* handler.c - parses a request, dispatches to an operation, builds the
 * response envelope:
 *   success: {"ok":true,"op":"<op>", ...body...}
 *   failure: {"ok":false,"error":{"code":"...","message":"..."}}
 */
#include "memlab.h"

#include <stdlib.h>
#include <string.h>

int memlab_handle(const char *input, SB *out)
{
    MlErr e;
    JVal *req;
    SB body;
    const char *op = NULL;
    int rc = -1;

    e.code[0] = e.msg[0] = '\0';
    sb_init(&body);
    req = json_parse(input, &e);
    if (!req) goto fail;

    if (req->t != J_OBJ) {
        err_set(&e, "invalid_request", "the request must be a JSON object");
        goto fail;
    }
    if (req_str(req, "op", 1, &op, &e)) goto fail;

    if      (strcmp(op, "alloc")   == 0) rc = op_alloc(req, &body, &e);
    else if (strcmp(op, "paging")  == 0) rc = op_paging(req, &body, &e);
    else if (strcmp(op, "replace") == 0) rc = op_replace(req, &body, &e);
    else if (strcmp(op, "compare") == 0) rc = op_compare(req, &body, &e);
    else {
        char safe[48];
        ml_safe(safe, sizeof safe, op);
        err_set(&e, "unknown_op", "unknown op '%s' (use alloc, paging, replace or compare)", safe);
    }
    if (rc == 0 && body.failed) {
        err_set(&e, "out_of_memory", "out of memory while building the response");
        rc = -1;
    }
    if (rc != 0) goto fail;

    sb_printf(out, "{\"ok\":true,\"op\":\"%s\",", op);
    if (body.d) sb_puts(out, body.d);
    sb_putc(out, '}');
    json_free(req);
    sb_free(&body);
    return out->failed ? 2 : 0;

fail:
    sb_free(out);
    sb_puts(out, "{\"ok\":false,\"error\":{\"code\":");
    sb_json_str(out, e.code[0] ? e.code : "internal_error");
    sb_puts(out, ",\"message\":");
    sb_json_str(out, e.msg);
    sb_puts(out, "}}");
    json_free(req);
    sb_free(&body);
    if (out->failed) return 2;
    return strcmp(e.code, "out_of_memory") == 0 ? 2 : 1;
}
