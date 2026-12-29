/* memlab.h - shared declarations for the MemLab C core.
 *
 * The core reads one JSON request, runs one simulation and writes one JSON
 * response. Everything a student sees in the web UI is computed here.
 */
#ifndef MEMLAB_H
#define MEMLAB_H

#include <stddef.h>

/* ---------------------------------------------------------------- limits */
#define ML_MAX_INPUT   (1 << 20)   /* bytes of request JSON accepted        */
#define ML_MAX_MEM     1048576L    /* simulated memory size (units)         */
#define ML_MAX_EVENTS  1000        /* allocation events per request         */
#define ML_MAX_LAYOUT  256         /* blocks in an initial layout           */
#define ML_MAX_REF     1000        /* length of a reference string          */
#define ML_MAX_FRAMES  64          /* physical frames for replacement       */
#define ML_MAX_PAGENO  9999        /* largest page number in a ref string   */
#define ML_MAX_PTE     1024        /* entries in a page table               */
#define ML_MAX_FRAMENO 4095        /* largest frame number in a page table  */
#define ML_MAX_TLB     16          /* TLB entries                           */
#define ML_MAX_ADDRS   1000        /* addresses per translation request     */
#define ML_PID_LEN     15          /* characters in a process id            */

/* ----------------------------------------------------------------- errors */
typedef struct {
    char code[32];
    char msg[256];
} MlErr;

void err_set(MlErr *e, const char *code, const char *fmt, ...);
/* Copy src into dst replacing anything that is not printable ASCII, so that
 * untrusted text can be put in an error message without breaking the JSON. */
void ml_safe(char *dst, size_t n, const char *src);

/* ---------------------------------------------------------- string builder */
typedef struct {
    char  *d;
    size_t len, cap;
    int    failed;               /* set when malloc/realloc failed */
} SB;

void sb_init(SB *s);
void sb_free(SB *s);
void sb_putc(SB *s, char c);
void sb_puts(SB *s, const char *str);
void sb_printf(SB *s, const char *fmt, ...);
void sb_json_str(SB *s, const char *str);   /* quoted + escaped */

/* -------------------------------------------------------------------- JSON */
typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } JType;

typedef struct JVal JVal;
struct JVal {
    JType  t;
    double num;
    int    b;
    char  *str;
    size_t n;                    /* array / object length          */
    JVal **items;                /* array elements / object values */
    char **keys;                 /* object keys                    */
};

JVal *json_parse(const char *text, MlErr *e);        /* NULL on error */
void  json_free(JVal *v);
const JVal *jobj_get(const JVal *o, const char *key);

/* Typed accessors. Each returns 0 on success, -1 on error (with *e filled). */
int jv_int(const JVal *v, const char *what, long long lo, long long hi,
           long long *out, MlErr *e);
int req_int(const JVal *o, const char *key, long long lo, long long hi,
            int required, long long def, long long *out, MlErr *e);
int req_str(const JVal *o, const char *key, int required, const char **out,
            MlErr *e);
int req_bool(const JVal *o, const char *key, int def, int *out, MlErr *e);
int req_arr(const JVal *o, const char *key, int required, size_t max,
            const JVal **out, MlErr *e);
int valid_pid(const char *s);

/* ------------------------------------------------------------- operations */
/* Each writes the *body* of the response object (no braces) into out. */
int op_alloc(const JVal *req, SB *out, MlErr *e);
int op_paging(const JVal *req, SB *out, MlErr *e);
int op_replace(const JVal *req, SB *out, MlErr *e);
int op_compare(const JVal *req, SB *out, MlErr *e);

/* Whole-request entry point used by main() and by the unit tests.
 * Returns 0 ok, 1 request error (error JSON written), 2 internal error. */
int memlab_handle(const char *input, SB *out);

#endif
