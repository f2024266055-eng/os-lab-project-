/* replace.c - page replacement: FIFO, LRU, Optimal and Clock.
 *
 * State per simulation: an array of frame slots (page number or -1), one
 * timestamp per slot (load time for FIFO, last-use time for LRU), one
 * reference bit per slot and a circular hand for Clock.
 *
 * Rules (documented in docs/PROTOCOL.md):
 *   - a fault first uses the lowest-numbered empty slot
 *   - FIFO evicts the slot with the oldest load time
 *   - LRU evicts the slot with the oldest last-use time
 *   - Optimal evicts the page whose next use is farthest away; pages never
 *     used again count as infinitely far, ties go to the lowest slot
 *   - Clock (second chance): a page gets its reference bit set when it is
 *     loaded and whenever it is hit. On a fault with full frames the hand
 *     sweeps, clearing set bits, and evicts the first slot whose bit is 0.
 *     After every load the hand moves to the slot after the loaded one.
 */
#include "memlab.h"

#include <stdlib.h>
#include <string.h>

enum { A_FIFO, A_LRU, A_OPT, A_CLOCK, A_COUNT };
static const char *const ALG[A_COUNT] = { "fifo", "lru", "optimal", "clock" };

static int parse_alg(const char *s)
{
    int i;
    for (i = 0; i < A_COUNT; i++) if (strcmp(s, ALG[i]) == 0) return i;
    return -1;
}

static void write_frames(SB *s, const int *frame, int k)
{
    int j;
    sb_putc(s, '[');
    for (j = 0; j < k; j++) {
        if (j) sb_putc(s, ',');
        if (frame[j] < 0) sb_puts(s, "null"); else sb_printf(s, "%d", frame[j]);
    }
    sb_putc(s, ']');
}

/* Runs one simulation. steps (optional) receives the JSON step array body,
 * fault_flags (optional, n entries) receives 1 for every fault.
 * Returns the number of faults. */
static int simulate(int alg, int k, const int *ref, int n, SB *steps,
                    unsigned char *fault_flags)
{
    int frame[ML_MAX_FRAMES], refbit[ML_MAX_FRAMES];
    long stamp[ML_MAX_FRAMES];
    int hand = 0, faults = 0, t, j;

    for (j = 0; j < k; j++) { frame[j] = -1; refbit[j] = 0; stamp[j] = 0; }

    for (t = 0; t < n; t++) {
        int page = ref[t], slot = -1, evicted = -1, hit;

        for (j = 0; j < k; j++) if (frame[j] == page) { slot = j; break; }
        hit = slot >= 0;

        if (hit) {
            if (alg == A_LRU) stamp[slot] = t;
            if (alg == A_CLOCK) refbit[slot] = 1;
        } else {
            faults++;
            for (j = 0; j < k; j++) if (frame[j] < 0) { slot = j; break; }
            if (slot < 0) {
                switch (alg) {
                case A_FIFO:
                case A_LRU:
                    slot = 0;
                    for (j = 1; j < k; j++) if (stamp[j] < stamp[slot]) slot = j;
                    break;
                case A_OPT: {
                    int farthest = -1;
                    for (j = 0; j < k; j++) {
                        int next = n, u;       /* n means "never used again" */
                        for (u = t + 1; u < n; u++)
                            if (ref[u] == frame[j]) { next = u; break; }
                        if (next > farthest) { farthest = next; slot = j; }
                    }
                    break;
                }
                default: /* A_CLOCK */
                    while (refbit[hand]) { refbit[hand] = 0; hand = (hand + 1) % k; }
                    slot = hand;
                    break;
                }
                evicted = frame[slot];
            }
            frame[slot] = page;
            stamp[slot] = t;
            if (alg == A_CLOCK) { refbit[slot] = 1; hand = (slot + 1) % k; }
        }

        if (fault_flags) fault_flags[t] = hit ? 0 : 1;
        if (steps) {
            if (t) sb_putc(steps, ',');
            sb_printf(steps, "{\"step\":%d,\"page\":%d,\"hit\":%s,\"fault\":%s,\"slot\":%d,\"evicted\":",
                      t + 1, page, hit ? "true" : "false", hit ? "false" : "true", slot);
            if (evicted < 0) sb_puts(steps, "null"); else sb_printf(steps, "%d", evicted);
            sb_puts(steps, ",\"frames\":");
            write_frames(steps, frame, k);
            if (alg == A_CLOCK) {
                sb_puts(steps, ",\"ref_bits\":[");
                for (j = 0; j < k; j++) sb_printf(steps, "%s%d", j ? "," : "", refbit[j]);
                sb_printf(steps, "],\"hand\":%d", hand);
            }
            sb_putc(steps, '}');
        }
    }
    return faults;
}

static void write_summary(SB *s, int n, int faults)
{
    int hits = n - faults;
    sb_printf(s, "\"accesses\":%d,\"faults\":%d,\"hits\":%d,\"hit_ratio\":%.4f,\"fault_ratio\":%.4f",
              n, faults, hits, n ? (double)hits / n : 0.0, n ? (double)faults / n : 0.0);
}

static int parse_common(const JVal *req, int *k, int **ref, int *n, MlErr *e)
{
    const JVal *arr;
    long long v;
    int i;

    *ref = NULL;
    if (req_int(req, "frames", 1, ML_MAX_FRAMES, 1, 0, &v, e)) return -1;
    *k = (int)v;
    if (req_arr(req, "reference", 1, ML_MAX_REF, &arr, e)) return -1;
    *n = (int)arr->n;
    *ref = (int *)calloc((size_t)*n + 1, sizeof(int));
    if (!*ref) { err_set(e, "out_of_memory", "out of memory"); return -1; }
    for (i = 0; i < *n; i++) {
        if (jv_int(arr->items[i], "reference page", 0, ML_MAX_PAGENO, &v, e)) {
            free(*ref); *ref = NULL; return -1;
        }
        (*ref)[i] = (int)v;
    }
    return 0;
}

int op_replace(const JVal *req, SB *out, MlErr *e)
{
    const char *name;
    int alg, k, n, faults, *ref = NULL;

    if (req_str(req, "algorithm", 1, &name, e)) return -1;
    alg = parse_alg(name);
    if (alg < 0) {
        err_set(e, "invalid_field", "'algorithm' must be one of fifo, lru, optimal, clock");
        return -1;
    }
    if (parse_common(req, &k, &ref, &n, e)) return -1;

    sb_printf(out, "\"algorithm\":\"%s\",\"frames\":%d,\"steps\":[", ALG[alg], k);
    faults = simulate(alg, k, ref, n, out, NULL);
    sb_puts(out, "],\"summary\":{");
    write_summary(out, n, faults);
    sb_putc(out, '}');
    free(ref);
    return 0;
}
