/* util.c - error helper and growable string builder. */
#include "memlab.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void err_set(MlErr *e, const char *code, const char *fmt, ...)
{
    va_list ap;
    if (!e) return;
    snprintf(e->code, sizeof e->code, "%s", code);
    va_start(ap, fmt);
    vsnprintf(e->msg, sizeof e->msg, fmt, ap);
    va_end(ap);
}

void ml_safe(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    if (n == 0) return;
    for (; src[i] && i + 1 < n; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c >= 0x20 && c <= 0x7e) ? (char)c : '?';
    }
    dst[i] = '\0';
}

/* ---- string builder ---------------------------------------------------- */

void sb_init(SB *s)
{
    s->d = NULL;
    s->len = s->cap = 0;
    s->failed = 0;
}

void sb_free(SB *s)
{
    free(s->d);
    sb_init(s);
}

static int sb_reserve(SB *s, size_t extra)
{
    size_t need, ncap;
    char *nd;
    if (s->failed) return -1;
    need = s->len + extra + 1;
    if (need <= s->cap) return 0;
    ncap = s->cap ? s->cap : 256;
    while (ncap < need) ncap *= 2;
    nd = (char *)realloc(s->d, ncap);
    if (!nd) { s->failed = 1; return -1; }
    s->d = nd;
    s->cap = ncap;
    return 0;
}

void sb_putc(SB *s, char c)
{
    if (sb_reserve(s, 1)) return;
    s->d[s->len++] = c;
    s->d[s->len] = '\0';
}

void sb_puts(SB *s, const char *str)
{
    size_t n = strlen(str);
    if (sb_reserve(s, n)) return;
    memcpy(s->d + s->len, str, n + 1);
    s->len += n;
}

void sb_printf(SB *s, const char *fmt, ...)
{
    va_list ap, ap2;
    int n;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n >= 0 && sb_reserve(s, (size_t)n) == 0) {
        vsnprintf(s->d + s->len, (size_t)n + 1, fmt, ap2);
        s->len += (size_t)n;
    }
    va_end(ap2);
}

void sb_json_str(SB *s, const char *str)
{
    sb_putc(s, '"');
    for (; *str; str++) {
        unsigned char c = (unsigned char)*str;
        if (c == '"' || c == '\\') { sb_putc(s, '\\'); sb_putc(s, (char)c); }
        else if (c < 0x20)         { sb_printf(s, "\\u%04x", c); }
        else                       { sb_putc(s, (char)c); }
    }
    sb_putc(s, '"');
}
