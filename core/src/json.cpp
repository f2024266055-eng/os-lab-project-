/* json.c - small strict JSON parser plus typed accessors for request fields.
 *
 * Strict means: RFC 8259 grammar, no trailing data, nesting depth <= 32,
 * no raw control characters in strings, finite numbers only.
 */
#include "memlab.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 32
#define DIG(c) ((c) >= '0' && (c) <= '9')

typedef struct {
    const char *s;
    size_t      i;
    MlErr      *e;
    int         depth;
} P;

static void perr(P *p, const char *what)
{
    err_set(p->e, "invalid_json", "%s at byte %zu", what, p->i);
}

static void ws(P *p)
{
    while (p->s[p->i] == ' ' || p->s[p->i] == '\t' ||
           p->s[p->i] == '\n' || p->s[p->i] == '\r')
        p->i++;
}

static JVal *mk(P *p, JType t)
{
    JVal *v = (JVal *)calloc(1, sizeof *v);
    if (!v) { err_set(p->e, "out_of_memory", "out of memory"); return NULL; }
    v->t = t;
    return v;
}

static JVal *parse_value(P *p);

void json_free(JVal *v)
{
    size_t i;
    if (!v) return;
    free(v->str);
    for (i = 0; i < v->n; i++) {
        json_free(v->items[i]);
        if (v->keys) free(v->keys[i]);
    }
    free(v->items);
    free(v->keys);
    free(v);
}

static int hex4(const char *s, unsigned *out)
{
    unsigned v = 0;
    int i;
    for (i = 0; i < 4; i++) {
        char c = s[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return -1;
    }
    *out = v;
    return 0;
}

/* p->i is at the opening quote. Returns a malloc'd, decoded string. */
static char *parse_string_raw(P *p)
{
    size_t start = ++p->i, j = start, k, o = 0;
    char *out;

    while (p->s[j] && p->s[j] != '"') {
        unsigned char c = (unsigned char)p->s[j];
        if (c < 0x20) { p->i = j; perr(p, "control character in string"); return NULL; }
        if (c == '\\') { j++; if (!p->s[j]) break; }
        j++;
    }
    if (p->s[j] != '"') { p->i = j; perr(p, "unterminated string"); return NULL; }

    out = (char *)malloc(j - start + 1);
    if (!out) { err_set(p->e, "out_of_memory", "out of memory"); return NULL; }

    for (k = start; k < j;) {
        char c = p->s[k++];
        if (c != '\\') { out[o++] = c; continue; }
        c = p->s[k++];
        switch (c) {
        case '"': case '\\': case '/': out[o++] = c; break;
        case 'b': out[o++] = '\b'; break;
        case 'f': out[o++] = '\f'; break;
        case 'n': out[o++] = '\n'; break;
        case 'r': out[o++] = '\r'; break;
        case 't': out[o++] = '\t'; break;
        case 'u': {
            unsigned cp;
            if (k + 4 > j || hex4(p->s + k, &cp) != 0) {
                p->i = k; perr(p, "bad \\u escape"); free(out); return NULL;
            }
            k += 4;
            if (cp == 0 || (cp >= 0xD800 && cp <= 0xDFFF)) {
                p->i = k; perr(p, "unsupported \\u escape"); free(out); return NULL;
            }
            if (cp < 0x80) out[o++] = (char)cp;
            else if (cp < 0x800) {
                out[o++] = (char)(0xC0 | (cp >> 6));
                out[o++] = (char)(0x80 | (cp & 0x3F));
            } else {
                out[o++] = (char)(0xE0 | (cp >> 12));
                out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                out[o++] = (char)(0x80 | (cp & 0x3F));
            }
            break;
        }
        default:
            p->i = k; perr(p, "bad escape"); free(out); return NULL;
        }
    }
    out[o] = '\0';
    p->i = j + 1;
    return out;
}

static JVal *parse_number(P *p)
{
    size_t st = p->i, j = st, len;
    char buf[64];
    JVal *v;
    double d;

    if (p->s[j] == '-') j++;
    if (p->s[j] == '0') j++;
    else if (p->s[j] >= '1' && p->s[j] <= '9') { while (DIG(p->s[j])) j++; }
    else { perr(p, "invalid number"); return NULL; }
    if (p->s[j] == '.') {
        j++;
        if (!DIG(p->s[j])) { p->i = j; perr(p, "invalid number"); return NULL; }
        while (DIG(p->s[j])) j++;
    }
    if (p->s[j] == 'e' || p->s[j] == 'E') {
        j++;
        if (p->s[j] == '+' || p->s[j] == '-') j++;
        if (!DIG(p->s[j])) { p->i = j; perr(p, "invalid number"); return NULL; }
        while (DIG(p->s[j])) j++;
    }
    len = j - st;
    if (len >= sizeof buf) { perr(p, "number too long"); return NULL; }
    memcpy(buf, p->s + st, len);
    buf[len] = '\0';
    d = strtod(buf, NULL);
    if (!isfinite(d)) { perr(p, "number out of range"); return NULL; }
    v = mk(p, J_NUM);
    if (!v) return NULL;
    v->num = d;
    p->i = j;
    return v;
}

static JVal *parse_container(P *p, int is_obj)
{
    JVal *v;
    size_t cap = 0;
    char close = is_obj ? '}' : ']';

    if (++p->depth > MAX_DEPTH) { perr(p, "nesting too deep"); return NULL; }
    p->i++;                                   /* skip [ or { */
    v = mk(p, is_obj ? J_OBJ : J_ARR);
    if (!v) return NULL;

    ws(p);
    if (p->s[p->i] == close) { p->i++; p->depth--; return v; }

    for (;;) {
        char *key = NULL;
        JVal *item;

        ws(p);
        if (is_obj) {
            if (p->s[p->i] != '"') { perr(p, "expected object key"); json_free(v); return NULL; }
            key = parse_string_raw(p);
            if (!key) { json_free(v); return NULL; }
            ws(p);
            if (p->s[p->i] != ':') { perr(p, "expected ':'"); free(key); json_free(v); return NULL; }
            p->i++;
            ws(p);
        }
        item = parse_value(p);
        if (!item) { free(key); json_free(v); return NULL; }

        if (v->n == cap) {
            size_t nc = cap ? cap * 2 : 8;
            JVal **ni = (JVal **)realloc(v->items, nc * sizeof *ni);
            if (ni) v->items = ni;
            if (is_obj && ni) {
                char **nk = (char **)realloc(v->keys, nc * sizeof *nk);
                if (nk) v->keys = nk; else ni = NULL;
            }
            if (!ni) {
                err_set(p->e, "out_of_memory", "out of memory");
                free(key); json_free(item); json_free(v); return NULL;
            }
            cap = nc;
        }
        v->items[v->n] = item;
        if (is_obj) v->keys[v->n] = key;
        v->n++;

        ws(p);
        if (p->s[p->i] == ',') { p->i++; continue; }
        if (p->s[p->i] == close) { p->i++; break; }
        perr(p, is_obj ? "expected ',' or '}'" : "expected ',' or ']'");
        json_free(v);
        return NULL;
    }
    p->depth--;
    return v;
}

static JVal *parse_value(P *p)
{
    char c = p->s[p->i];
    JVal *v;

    if (c == '{') return parse_container(p, 1);
    if (c == '[') return parse_container(p, 0);
    if (c == '"') {
        char *s = parse_string_raw(p);
        if (!s) return NULL;
        v = mk(p, J_STR);
        if (!v) { free(s); return NULL; }
        v->str = s;
        return v;
    }
    if (c == '-' || DIG(c)) return parse_number(p);
    if (strncmp(p->s + p->i, "true", 4) == 0) {
        v = mk(p, J_BOOL); if (v) { v->b = 1; p->i += 4; } return v;
    }
    if (strncmp(p->s + p->i, "false", 5) == 0) {
        v = mk(p, J_BOOL); if (v) { v->b = 0; p->i += 5; } return v;
    }
    if (strncmp(p->s + p->i, "null", 4) == 0) {
        v = mk(p, J_NULL); if (v) p->i += 4; return v;
    }
    perr(p, c ? "unexpected character" : "unexpected end of input");
    return NULL;
}

JVal *json_parse(const char *text, MlErr *e)
{
    P p;
    JVal *v;
    p.s = text; p.i = 0; p.e = e; p.depth = 0;
    ws(&p);
    v = parse_value(&p);
    if (!v) return NULL;
    ws(&p);
    if (p.s[p.i] != '\0') {
        perr(&p, "unexpected data after JSON value");
        json_free(v);
        return NULL;
    }
    return v;
}

const JVal *jobj_get(const JVal *o, const char *key)
{
    size_t i;
    if (!o || o->t != J_OBJ) return NULL;
    for (i = 0; i < o->n; i++)
        if (strcmp(o->keys[i], key) == 0) return o->items[i];
    return NULL;
}

/* ------------------------------------------------------ typed accessors */

int jv_int(const JVal *v, const char *what, long long lo, long long hi,
           long long *out, MlErr *e)
{
    if (!v || v->t != J_NUM || v->num != floor(v->num) ||
        v->num < (double)lo || v->num > (double)hi) {
        err_set(e, "invalid_field", "'%s' must be an integer between %lld and %lld",
                what, lo, hi);
        return -1;
    }
    *out = (long long)v->num;
    return 0;
}

static const JVal *present(const JVal *o, const char *key)
{
    const JVal *v = jobj_get(o, key);
    return (v && v->t != J_NULL) ? v : NULL;
}

int req_int(const JVal *o, const char *key, long long lo, long long hi,
            int required, long long def, long long *out, MlErr *e)
{
    const JVal *v = present(o, key);
    if (!v) {
        if (required) { err_set(e, "missing_field", "'%s' is required", key); return -1; }
        *out = def;
        return 0;
    }
    return jv_int(v, key, lo, hi, out, e);
}

int req_str(const JVal *o, const char *key, int required, const char **out,
            MlErr *e)
{
    const JVal *v = present(o, key);
    if (!v) {
        if (required) { err_set(e, "missing_field", "'%s' is required", key); return -1; }
        *out = NULL;
        return 0;
    }
    if (v->t != J_STR) { err_set(e, "invalid_field", "'%s' must be a string", key); return -1; }
    *out = v->str;
    return 0;
}

int req_bool(const JVal *o, const char *key, int def, int *out, MlErr *e)
{
    const JVal *v = present(o, key);
    if (!v) { *out = def; return 0; }
    if (v->t != J_BOOL) { err_set(e, "invalid_field", "'%s' must be true or false", key); return -1; }
    *out = v->b;
    return 0;
}

int req_arr(const JVal *o, const char *key, int required, size_t max,
            const JVal **out, MlErr *e)
{
    const JVal *v = present(o, key);
    if (!v) {
        if (required) { err_set(e, "missing_field", "'%s' is required", key); return -1; }
        *out = NULL;
        return 0;
    }
    if (v->t != J_ARR) { err_set(e, "invalid_field", "'%s' must be an array", key); return -1; }
    if (v->n > max) {
        err_set(e, "limit_exceeded", "'%s' may contain at most %zu items", key, max);
        return -1;
    }
    *out = v;
    return 0;
}

int valid_pid(const char *s)
{
    size_t n = strlen(s), i;
    if (n < 1 || n > ML_PID_LEN) return 0;
    for (i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
            return 0;
    }
    return 1;
}
