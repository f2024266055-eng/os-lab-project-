#include "memlab.h"

#include <array>

namespace {
struct TlbEntry {
    int page = -1;
    int frame = -1;
    size_t last_used = 0;
};
}

int op_paging(const JVal *req, SB *out, MlErr *e)
{
    long long page_size, frame_count, capacity;
    const JVal *addresses, *mappings;
    if (req_int(req, "page_size", 1, ML_MAX_MEM, 1, 0, &page_size, e) ||
        req_int(req, "frame_count", 1, ML_MAX_FRAMENO + 1, 1, 0, &frame_count, e) ||
        req_int(req, "tlb_size", 0, ML_MAX_TLB, 0, 4, &capacity, e) ||
        req_arr(req, "page_table", 0, ML_MAX_PTE, &mappings, e) ||
        req_arr(req, "addresses", 1, ML_MAX_ADDRS, &addresses, e)) return -1;

    std::array<int, ML_MAX_PAGENO + 1> table;
    table.fill(-1);
    std::array<bool, ML_MAX_FRAMENO + 1> occupied{};
    for (size_t i = 0; mappings && i < mappings->n; ++i) {
        long long page, frame;
        const auto *entry = mappings->items[i];
        if (req_int(entry, "page", 0, ML_MAX_PAGENO, 1, 0, &page, e) ||
            req_int(entry, "frame", 0, frame_count - 1, 1, 0, &frame, e)) return -1;
        if (table[page] >= 0 || occupied[frame]) {
            err_set(e, "invalid_field", "page table entries must use distinct pages and frames");
            return -1;
        }
        table[page] = static_cast<int>(frame);
        occupied[frame] = true;
    }

    std::array<TlbEntry, ML_MAX_TLB> tlb{};
    int hits = 0, faults = 0, unmapped = 0, next_frame = 0;
    sb_printf(out, "\"page_size\":%lld,\"frame_count\":%lld,\"tlb_size\":%lld,\"steps\":[",
              page_size, frame_count, capacity);
    for (size_t i = 0; i < addresses->n; ++i) {
        long long address;
        if (jv_int(addresses->items[i], "address", 0,
                   (ML_MAX_PAGENO + 1LL) * page_size - 1, &address, e)) return -1;
        const int page = static_cast<int>(address / page_size);
        const long long offset = address % page_size;
        const auto end = tlb.begin() + capacity;
        auto match = tlb.begin();
        while (match != end && match->page != page) ++match;
        const bool hit = match != end;
        int frame = hit ? match->frame : table[page];
        const bool page_fault = frame < 0;
        if (hit) {
            ++hits;
            match->last_used = i + 1;
        }
        if (page_fault) {
            ++faults;
            while (next_frame < frame_count && occupied[next_frame]) ++next_frame;
            if (next_frame < frame_count) {
                frame = next_frame++;
                occupied[frame] = true;
                table[page] = frame;
            } else {
                ++unmapped;
            }
        }
        if (!hit && frame >= 0 && capacity > 0) {
            auto oldest = tlb.begin();
            for (auto entry = tlb.begin(); entry != end; ++entry) {
                if (entry->last_used < oldest->last_used) oldest = entry;
            }
            *oldest = {page, frame, i + 1};
        }
        if (i > 0) sb_putc(out, ',');
        sb_printf(out, "{\"step\":%zu,\"logical_address\":%lld,\"page\":%d,\"offset\":%lld,"
                       "\"tlb_hit\":%s,\"page_fault\":%s,\"frame\":",
                  i + 1, address, page, offset, hit ? "true" : "false", page_fault ? "true" : "false");
        if (frame < 0) {
            sb_puts(out, "null,\"physical_address\":null}");
        } else {
            sb_printf(out, "%d,\"physical_address\":%lld}", frame, frame * page_size + offset);
        }
    }
    sb_printf(out, "],\"summary\":{\"tlb_hits\":%d,\"tlb_misses\":%zu,"
                   "\"page_faults\":%d,\"unmapped\":%d}",
              hits, addresses->n - static_cast<size_t>(hits), faults, unmapped);
    return 0;
}
