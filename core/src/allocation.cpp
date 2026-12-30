#include "memlab.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <list>
#include <new>

namespace {
struct Block {
    long start;
    long size;
    const char *pid;  // Null denotes a free block. IDs belong to the input JSON.
};
using Blocks = std::list<Block>;

enum class Policy { First, Best, Worst, Next };

Blocks::iterator choose_block(Blocks &blocks, long size, Policy policy, long &start)
{
    auto choice = blocks.end();
    const long cursor = start;
    for (auto it = blocks.begin(); it != blocks.end(); ++it) {
        if (it->pid || it->size < size) continue;
        if (policy == Policy::Next) {
            const long candidate = std::max(cursor, it->start);
            if (it->start + it->size - candidate >= size) {
                start = candidate;
                return it;
            }
            if (choice == blocks.end()) choice = it;  // First hole after wrapping.
        } else if (choice == blocks.end() ||
                   (policy == Policy::Best && it->size < choice->size) ||
                   (policy == Policy::Worst && it->size > choice->size)) {
            choice = it;
            if (policy == Policy::First) break;
        }
    }
    if (choice != blocks.end()) start = choice->start;
    return choice;
}

void coalesce(Blocks &blocks, Blocks::iterator block)
{
    block->pid = nullptr;
    if (block != blocks.begin()) {
        const auto previous = std::prev(block);
        if (!previous->pid) {
            previous->size += block->size;
            blocks.erase(block);
            block = previous;
        }
    }
    const auto next = std::next(block);
    if (next != blocks.end() && !next->pid) {
        block->size += next->size;
        blocks.erase(next);
    }
}

void write_layout(SB *out, const Blocks &blocks, long total)
{
    long free = 0;
    long largest = 0;
    const char *separator = "";
    sb_puts(out, "\"blocks\":[");
    for (const auto &block : blocks) {
        sb_printf(out, "%s{\"start\":%ld,\"size\":%ld,\"free\":%s,\"pid\":",
                  separator, block.start, block.size, block.pid ? "false" : "true");
        if (block.pid) {
            sb_json_str(out, block.pid);
        } else {
            sb_puts(out, "null");
            free += block.size;
            largest = std::max(largest, block.size);
        }
        sb_putc(out, '}');
        separator = ",";
    }
    sb_printf(out, "],\"stats\":{\"used\":%ld,\"free\":%ld,\"largest_free\":%ld,"
                   "\"internal_fragmentation\":0,\"external_fragmentation\":%ld}",
              total - free, free, largest, free - largest);
}
}

int op_alloc(const JVal *req, SB *out, MlErr *e)
{
    long long memory;
    const char *name;
    const JVal *operations;
    if (req_int(req, "total_memory", 1, ML_MAX_MEM, 1, 0, &memory, e) ||
        req_str(req, "policy", 1, &name, e) ||
        req_arr(req, "operations", 1, ML_MAX_EVENTS, &operations, e)) return -1;

    Policy policy;
    if (std::strcmp(name, "first_fit") == 0) policy = Policy::First;
    else if (std::strcmp(name, "best_fit") == 0) policy = Policy::Best;
    else if (std::strcmp(name, "worst_fit") == 0) policy = Policy::Worst;
    else if (std::strcmp(name, "next_fit") == 0) policy = Policy::Next;
    else {
        err_set(e, "invalid_field", "'policy' must be first_fit, best_fit, worst_fit or next_fit");
        return -1;
    }

    try {
        const long total = static_cast<long>(memory);
        Blocks blocks{{0, total, nullptr}};
        long cursor = 0;
        sb_printf(out, "\"total_memory\":%ld,\"policy\":", total);
        sb_json_str(out, name);
        sb_puts(out, ",\"steps\":[");
        for (size_t index = 0; index < operations->n; ++index) {
            const auto *operation = operations->items[index];
            const char *type;
            const char *pid;
            if (req_str(operation, "type", 1, &type, e) ||
                req_str(operation, "pid", 1, &pid, e)) return -1;
            if (!valid_pid(pid)) {
                err_set(e, "invalid_field", "'pid' must contain 1 to 15 letters, digits, underscores, dots or hyphens");
                return -1;
            }
            auto process = std::find_if(blocks.begin(), blocks.end(), [pid](const Block &block) {
                return block.pid && std::strcmp(block.pid, pid) == 0;
            });
            long allocated_start = -1;
            const char *outcome;
            if (std::strcmp(type, "alloc") == 0) {
                long long requested;
                if (req_int(operation, "size", 1, ML_MAX_MEM, 1, 0, &requested, e)) return -1;
                const long size = static_cast<long>(requested);
                long start = cursor;
                if (process != blocks.end()) {
                    outcome = "duplicate_pid";
                } else {
                    const auto hole = choose_block(blocks, size, policy, start);
                    if (hole == blocks.end()) {
                        outcome = "insufficient_contiguous_memory";
                    } else {
                        const long end = hole->start + hole->size;
                        if (hole->start < start) blocks.insert(hole, {hole->start, start - hole->start, nullptr});
                        if (start + size < end) blocks.insert(std::next(hole), {start + size, end - start - size, nullptr});
                        *hole = {start, size, pid};
                        cursor = (start + size) % total;
                        allocated_start = start;
                        outcome = "allocated";
                    }
                }
            } else if (std::strcmp(type, "free") == 0) {
                outcome = "unknown_pid";
                if (process != blocks.end()) {
                    coalesce(blocks, process);
                    outcome = "freed";
                }
            } else {
                err_set(e, "invalid_field", "'type' must be alloc or free");
                return -1;
            }
            if (index > 0) sb_putc(out, ',');
            sb_printf(out, "{\"step\":%zu,\"type\":\"%s\",\"pid\":", index + 1, type);
            sb_json_str(out, pid);
            sb_printf(out, ",\"outcome\":\"%s\",\"start\":", outcome);
            if (allocated_start < 0) sb_puts(out, "null");
            else sb_printf(out, "%ld", allocated_start);
            sb_putc(out, '}');
        }
        sb_puts(out, "],");
        write_layout(out, blocks, total);
    } catch (const std::bad_alloc &) {
        err_set(e, "out_of_memory", "out of memory while simulating contiguous allocation");
        return -1;
    }
    return 0;
}
