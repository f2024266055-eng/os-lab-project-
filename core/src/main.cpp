/* main.c - command line wrapper.
 *
 *   memlab              read one JSON request from stdin
 *   memlab request.json read it from a file instead
 *
 * Writes one JSON response line to stdout.
 * Exit status: 0 ok, 1 invalid request (error JSON still on stdout),
 *              2 internal error (I/O, out of memory).
 */
#include "memlab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

static int fail_io(const char *code, const char *msg)
{
    printf("{\"ok\":false,\"error\":{\"code\":\"%s\",\"message\":\"%s\"}}\n", code, msg);
    return 2;
}

int main(int argc, char **argv)
{
    FILE *f = stdin;
    char *buf;
    size_t len = 0, n;
    SB out;
    int rc;

#ifndef _WIN32
    alarm(10);                                  /* hard stop for runaway input */
#endif
    if (argc > 2) return fail_io("usage", "usage: memlab [request.json]");
    if (argc == 2) {
        f = fopen(argv[1], "rb");
        if (!f) return fail_io("io_error", "cannot open the request file");
    }

    buf = (char *)malloc((size_t)ML_MAX_INPUT + 2);
    if (!buf) {
        if (f != stdin) fclose(f);
        return fail_io("out_of_memory", "out of memory");
    }
    while (len < (size_t)ML_MAX_INPUT + 1 &&
           (n = fread(buf + len, 1, (size_t)ML_MAX_INPUT + 1 - len, f)) > 0)
        len += n;
    buf[len] = '\0';
    if (ferror(f)) {
        if (f != stdin) fclose(f);
        free(buf);
        return fail_io("io_error", "cannot read the request");
    }
    if (f != stdin) fclose(f);

    if (len > (size_t)ML_MAX_INPUT) {
        free(buf);
        printf("{\"ok\":false,\"error\":{\"code\":\"input_too_large\",\"message\":\"request is larger than %d bytes\"}}\n",
               ML_MAX_INPUT);
        return 1;
    }
    if (strlen(buf) != len) {                   /* embedded NUL byte */
        free(buf);
        printf("{\"ok\":false,\"error\":{\"code\":\"invalid_json\",\"message\":\"request contains a NUL byte\"}}\n");
        return 1;
    }

    sb_init(&out);
    rc = memlab_handle(buf, &out);
    free(buf);
    if (rc == 2 || out.failed || !out.d) {
        sb_free(&out);
        return fail_io("out_of_memory", "out of memory");
    }
    fputs(out.d, stdout);
    fputc('\n', stdout);
    sb_free(&out);
    return rc;
}
