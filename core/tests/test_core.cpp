/* test_core.c - unit tests for the MemLab core.
 *
 * Every expected number in here was worked out by hand (see the comment above
 * each case) and is NOT copied from the program's output. The tests call
 * memlab_handle() exactly like the command line tool does.
 */
#include "memlab.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0, failures = 0;

#define FAIL(...) do { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                       printf(__VA_ARGS__); printf("\n"); } while (0)
#define CHECK(cond, ...) do { checks++; if (!(cond)) FAIL(__VA_ARGS__); } while (0)

/* ----------------------------------------------------------- test helpers */

static JVal *run(const char *req, int *rc)
{
    SB out;
    MlErr e;
    JVal *v;
    sb_init(&out);
    *rc = memlab_handle(req, &out);
    v = json_parse(out.d ? out.d : "", &e);
    CHECK(v != NULL, "response is not valid JSON: %s", out.d ? out.d : "(null)");
    sb_free(&out);
    return v;
}

/* "steps.2.stats.free" -> follows keys and array indexes */
static const JVal *at(const JVal *v, const char *path)
{
    char buf[160], *tok, *save = NULL;
    snprintf(buf, sizeof buf, "%s", path);
    for (tok = strtok_r(buf, ".", &save); tok && v; tok = strtok_r(NULL, ".", &save)) {
        if (v->t == J_ARR && isdigit((unsigned char)tok[0])) {
            size_t i = (size_t)atoi(tok);
            v = i < v->n ? v->items[i] : NULL;
        } else {
            v = jobj_get(v, tok);
        }
    }
    return v;
}

static void ck_num(const JVal *v, const char *path, double want)
{
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_NUM || fabs(x->num - want) > 1e-9)
        FAIL("%s: want %g, got %s", path, want,
             !x ? "(missing)" : x->t == J_NUM ? "a different number" : "wrong type");
    else return;
    if (x && x->t == J_NUM) printf("      got %g\n", x->num);
}

static void ck_str(const JVal *v, const char *path, const char *want)
{
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_STR || strcmp(x->str, want) != 0)
        FAIL("%s: want \"%s\", got \"%s\"", path, want, x && x->t == J_STR ? x->str : "(missing/other)");
}

static void ck_bool(const JVal *v, const char *path, int want)
{
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_BOOL || x->b != want) FAIL("%s: want %s", path, want ? "true" : "false");
}

static void ck_null(const JVal *v, const char *path)
{
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_NULL) FAIL("%s: want null", path);
}

static void ck_len(const JVal *v, const char *path, size_t want)
{
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_ARR || x->n != want)
        FAIL("%s: want array of %zu, got %zu", path, want, x && x->t == J_ARR ? x->n : (size_t)9999);
}

static void ck_ints(const JVal *v, const char *path, const int *want, int n)
{
    int i;
    const JVal *x = at(v, path);
    checks++;
    if (!x || x->t != J_ARR || (int)x->n != n) { FAIL("%s: wrong array length", path); return; }
    for (i = 0; i < n; i++) {
        const JVal *it = x->items[i];
        if (want[i] < 0) { if (it->t != J_NULL) FAIL("%s[%d]: want null", path, i); }
        else if (it->t != J_NUM || (int)it->num != want[i]) FAIL("%s[%d]: want %d", path, i, want[i]);
    }
}

/* Run a request that must be rejected: rc 1, ok=false and the given code. */
static void expect_error(const char *label, const char *req, const char *code)
{
    int rc;
    JVal *r = run(req, &rc);
    checks++;
    if (rc != 1) FAIL("%s: want rc 1, got %d", label, rc);
    ck_bool(r, "ok", 0);
    if (code) {
        const JVal *c = at(r, "error.code");
        checks++;
        if (!c || c->t != J_STR || strcmp(c->str, code) != 0)
            FAIL("%s: want error code %s, got %s", label, code, c && c->t == J_STR ? c->str : "?");
    }
    json_free(r);
}

/* --------------------------------------------------- contiguous allocation */

/* --------------------------------------------------------- page replacement */

static void replace_req(char *buf, size_t n, const char *alg, int frames, const char *ref)
{
    snprintf(buf, n, "{\"op\":\"replace\",\"algorithm\":\"%s\",\"frames\":%d,\"reference\":[%s]}", alg, frames, ref);
}

/* Belady's anomaly, FIFO, 1 2 3 4 1 2 5 1 2 3 4 5:
 *  3 frames: faults on 1 2 3 4 1 2 5 3 4 = 9   (hits: 1 2 5? no - hits at the 2nd 1,2 and 5th... = 3)
 *  4 frames: faults on 1 2 3 4 5 1 2 3 4 5 = 10 (hits 2)
 * Walk of the 3-frame run (frames after each access):
 *  1:[1] 2:[1,2] 3:[1,2,3] 4:[4,2,3] 1:[4,1,3] 2:[4,1,2] 5:[5,1,2] 1:hit 2:hit 3:[5,3,2] 4:[5,3,4] 5:hit */
static void test_belady(void)
{
    char req[512];
    int rc;
    JVal *r;
    static const int f3_after4[] = { 4, 2, 3 };
    static const int f3_after7[] = { 5, 1, 2 };

    replace_req(req, sizeof req, "fifo", 3, "1,2,3,4,1,2,5,1,2,3,4,5");
    r = run(req, &rc);
    CHECK(rc == 0, "rc %d", rc);
    ck_num(r, "summary.faults", 9);
    ck_num(r, "summary.hits", 3);
    ck_num(r, "summary.accesses", 12);
    ck_ints(r, "steps.3.frames", f3_after4, 3);
    ck_num(r, "steps.3.evicted", 1);
    ck_ints(r, "steps.6.frames", f3_after7, 3);
    ck_bool(r, "steps.7.hit", 1);
    ck_bool(r, "steps.8.hit", 1);
    ck_bool(r, "steps.11.hit", 1);
    ck_null(r, "steps.0.evicted");
    json_free(r);

    replace_req(req, sizeof req, "fifo", 4, "1,2,3,4,1,2,5,1,2,3,4,5");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 10);
    ck_num(r, "summary.hits", 2);
    json_free(r);
}

/* Textbook string 7 0 1 2 0 3 0 4 2 3 0 3 2 1 2 0 1 7 0 1, 3 frames:
 * FIFO 15, LRU 12, Optimal 9 (the standard published answers). */
static void test_textbook_string(void)
{
    char req[512];
    int rc;
    JVal *r;
    const char *ref = "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1";
    static const struct { const char *alg; int faults; } want[] = {
        { "fifo", 15 }, { "lru", 12 }, { "optimal", 9 }
    };
    size_t i;
    for (i = 0; i < sizeof want / sizeof want[0]; i++) {
        replace_req(req, sizeof req, want[i].alg, 3, ref);
        r = run(req, &rc);
        ck_num(r, "summary.faults", want[i].faults);
        json_free(r);
    }
}

/* LRU, 2 frames, 1 2 1 3 2:
 *  1 fault, 2 fault, 1 hit, 3 fault (LRU is 2 -> frames [1,3]), 2 fault (LRU is 1) = 4 */
static void test_lru_small(void)
{
    char req[256];
    int rc;
    JVal *r;
    static const int after4[] = { 1, 3 };
    replace_req(req, sizeof req, "lru", 2, "1,2,1,3,2");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 4);
    ck_num(r, "steps.3.evicted", 2);
    ck_ints(r, "steps.3.frames", after4, 2);
    ck_num(r, "steps.4.evicted", 1);
    ck_bool(r, "steps.2.hit", 1);
    json_free(r);
}

/* Optimal, 2 frames, 1 2 3 1 2:
 *  3 arrives: 1 is used at index 3, 2 at index 4 -> evict 2. 1 hits.
 *  2 faults: neither 1 nor 3 is used again -> tie -> lowest slot (page 1). 4 faults. */
static void test_optimal_small(void)
{
    char req[256];
    int rc;
    JVal *r;
    replace_req(req, sizeof req, "optimal", 2, "1,2,3,1,2");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 4);
    ck_num(r, "steps.2.evicted", 2);
    ck_bool(r, "steps.3.hit", 1);
    ck_num(r, "steps.4.evicted", 1);
    json_free(r);
}

/* Clock, 3 frames, 1 2 3 4 2 5 (second-chance semantics, see replace.c):
 *  1,2,3 load slots 0,1,2 with ref bits set; hand wraps to 0.
 *  4: full; hand sweeps 0,1,2 clearing bits then evicts slot 0 (page 1)
 *     frames [4,2,3] bits [1,0,0] hand 1
 *  2: hit in slot 1 -> bit set: bits [1,1,0]
 *  5: hand at 1: bit set -> clear, move on; slot 2 bit 0 -> evict page 3
 *     frames [4,2,5] bits [1,0,1] hand 0.  FIFO would have evicted 2 instead. */
static void test_clock_small(void)
{
    char req[256];
    int rc;
    JVal *r;
    static const int fr3[] = { 4, 2, 3 }, bits3[] = { 1, 0, 0 };
    static const int fr5[] = { 4, 2, 5 }, bits5[] = { 1, 0, 1 }, bits4[] = { 1, 1, 0 };
    replace_req(req, sizeof req, "clock", 3, "1,2,3,4,2,5");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 5);
    ck_num(r, "steps.3.evicted", 1);
    ck_ints(r, "steps.3.frames", fr3, 3);
    ck_ints(r, "steps.3.ref_bits", bits3, 3);
    ck_num(r, "steps.3.hand", 1);
    ck_bool(r, "steps.4.hit", 1);
    ck_ints(r, "steps.4.ref_bits", bits4, 3);
    ck_num(r, "steps.5.evicted", 3);
    ck_ints(r, "steps.5.frames", fr5, 3);
    ck_ints(r, "steps.5.ref_bits", bits5, 3);
    ck_num(r, "steps.5.hand", 0);
    json_free(r);
}

static void test_replace_edges(void)
{
    char req[512];
    int rc;
    JVal *r;
    static const int one[] = { 3 };

    /* empty reference string: zero everything, no division by zero */
    replace_req(req, sizeof req, "lru", 3, "");
    r = run(req, &rc);
    CHECK(rc == 0, "empty ref rc %d", rc);
    ck_num(r, "summary.faults", 0);
    ck_num(r, "summary.hit_ratio", 0);
    ck_len(r, "steps", 0);
    json_free(r);

    /* one frame: every change of page is a fault */
    replace_req(req, sizeof req, "fifo", 1, "3,3,4,4,3");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 3);
    ck_ints(r, "steps.1.frames", one, 1);
    json_free(r);

    /* more frames than distinct pages: only compulsory faults */
    replace_req(req, sizeof req, "optimal", 8, "1,2,3,1,2,3,1,2,3");
    r = run(req, &rc);
    ck_num(r, "summary.faults", 3);
    json_free(r);

    /* largest legal page number and frame count */
    replace_req(req, sizeof req, "clock", 64, "0,9999,0,9999");
    r = run(req, &rc);
    CHECK(rc == 0, "limits rc %d", rc);
    ck_num(r, "summary.faults", 2);
    json_free(r);
}

static void test_replace_validation(void)
{
    char req[256];
    expect_error("frames 0", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":0,\"reference\":[1]}", "invalid_field");
    expect_error("frames 65", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":65,\"reference\":[1]}", "invalid_field");
    expect_error("frames missing", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"reference\":[1]}", "missing_field");
    expect_error("frames text", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":\"3\",\"reference\":[1]}", "invalid_field");
    expect_error("bad algorithm", "{\"op\":\"replace\",\"algorithm\":\"mru\",\"frames\":3,\"reference\":[1]}", "invalid_field");
    expect_error("algorithm missing", "{\"op\":\"replace\",\"frames\":3,\"reference\":[1]}", "missing_field");
    expect_error("reference missing", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3}", "missing_field");
    expect_error("reference not array", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":\"1,2\"}", "invalid_field");
    expect_error("negative page", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[1,-1]}", "invalid_field");
    expect_error("page too big", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[10000]}", "invalid_field");
    expect_error("fractional page", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[1.5]}", "invalid_field");
    expect_error("null page", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[null]}", "invalid_field");
    expect_error("string page", "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[\"1\"]}", "invalid_field");

    /* reference string over the 1000 entry limit */
    {
        size_t cap = 1001 * 3 + 128, len = 0;
        char *big = (char *)malloc(cap);
        int i;
        len += (size_t)snprintf(big + len, cap - len, "{\"op\":\"replace\",\"algorithm\":\"fifo\",\"frames\":3,\"reference\":[");
        for (i = 0; i < 1001; i++) len += (size_t)snprintf(big + len, cap - len, "%s1", i ? "," : "");
        snprintf(big + len, cap - len, "]}");
        expect_error("reference 1001 entries", big, "limit_exceeded");
        free(big);
    }
    (void)req;
}

/* ------------------------------------------------------------------ compare */

/* ------------------------------------------------------------------- paging */

/* ---------------------------------------------------------- generic / JSON */

static void test_protocol_errors(void)
{
    char deep[200];
    int i, rc;
    SB out;

    expect_error("empty input", "", "invalid_json");
    expect_error("whitespace only", "   \n", "invalid_json");
    expect_error("garbage", "not json", "invalid_json");
    expect_error("truncated", "{\"op\":\"replace\"", "invalid_json");
    expect_error("trailing garbage", "{\"op\":\"replace\"} x", "invalid_json");
    expect_error("trailing comma", "{\"op\":\"replace\",}", "invalid_json");
    expect_error("single quotes", "{'op':'replace'}", "invalid_json");
    expect_error("leading zero", "{\"op\":\"alloc\",\"x\":01}", "invalid_json");
    expect_error("bad escape", "{\"op\":\"a\\qb\"}", "invalid_json");
    expect_error("surrogate escape", "{\"op\":\"\\ud800\"}", "invalid_json");
    expect_error("raw newline in string", "{\"op\":\"re\nplace\"}", "invalid_json");
    expect_error("huge exponent", "{\"op\":\"alloc\",\"x\":1e999}", "invalid_json");
    expect_error("array at top level", "[1,2]", "invalid_request");
    expect_error("number at top level", "42", "invalid_request");
    expect_error("op missing", "{}", "missing_field");
    expect_error("op wrong type", "{\"op\":5}", "invalid_field");
    expect_error("op unknown", "{\"op\":\"defrag\"}", "unknown_op");
    expect_error("op with high bytes", "{\"op\":\"\xff\xfe\"}", "unknown_op");

    for (i = 0; i < 100; i++) deep[i] = '[';
    deep[100] = '\0';
    expect_error("nesting too deep", deep, "invalid_json");

    /* an error message must itself be valid JSON even for hostile input */
    {
        JVal *r = run("{\"op\":\"\xff\"\\\"}", &rc);
        json_free(r);
    }
    sb_init(&out);
    rc = memlab_handle("{\"op\":\"zz\\\"zz\"}", &out);
    CHECK(rc == 1 && out.d && strstr(out.d, "unknown_op"), "quote in op name");
    sb_free(&out);
}

/* Largest legal reference string and frame count, run under ASan/UBSan. */
static void test_max_replace(void)
{
    static const char *algs[] = { "fifo", "lru", "optimal", "clock" };
    char *big = (char *)malloc(20000);
    int a, i, rc;
    for (a = 0; a < 4; a++) {
        size_t len = (size_t)sprintf(big, "{\"op\":\"replace\",\"algorithm\":\"%s\",\"frames\":64,\"reference\":[", algs[a]);
        JVal *r;
        for (i = 0; i < 1000; i++) len += (size_t)sprintf(big + len, "%s%d", i ? "," : "", (i * 7919) % 100);
        sprintf(big + len, "]}");
        r = run(big, &rc);
        CHECK(rc == 0, "%s 1000 refs rc %d", algs[a], rc);
        ck_str(r, "algorithm", algs[a]);
        ck_len(r, "steps", 1000);
        json_free(r);
    }
    free(big);
}

int main(void)
{
    /* Exercise dispatch for the two teammate modules pending integration. */
    expect_error("allocation dispatch", "{\"op\":\"alloc\"}", "not_implemented");
    expect_error("paging dispatch", "{\"op\":\"paging\"}", "not_implemented");
    test_belady();
    test_textbook_string();
    test_lru_small();
    test_optimal_small();
    test_clock_small();
    test_replace_edges();
    test_replace_validation();
    test_protocol_errors();
    test_max_replace();

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
