# MemLab core JSON protocol

Send one JSON object on standard input. Read one JSON object on standard output. Exit status 0 indicates success, 1 indicates a request error, and 2 indicates an internal or I/O error. Successful responses contain `ok: true` and the operation name. Request errors contain `ok: false` and an error code and message.

## Contiguous allocation

Set `op` to `alloc` and include `total_memory`, a lowercase `policy`, and the list of `operations`. Use `type: "alloc"` with `pid` and `size` to allocate. Use `type: "free"` with `pid` to deallocate. Process IDs contain up to 15 letters, digits, underscores, hyphens or dots.

The final block map gives each block's start, size and process ID. Adjacent free blocks are coalesced. External fragmentation is total free memory minus the largest free block. Exact splitting produces zero internal fragmentation. Each step reports a successful allocation or free, a duplicate or unknown process ID, or insufficient contiguous space. Next Fit starts at the end of its last successful allocation and wraps around.

See the [allocation example](../core/examples/allocation.json). The HTTP endpoint `POST /api/simulate/allocation` supplies the operation name.

## Paging and TLB

Set `op` to `paging` and include `page_size`, `frame_count`, and a list of logical `addresses`. Optionally set `tlb_size` (default 4, or 0 to disable) and an initial `page_table` of distinct page and frame mappings. A miss consults the page table. A page fault receives the lowest available physical frame. Once frames are exhausted, the translation reports a null frame and physical address.

Each step reports the page, offset, TLB outcome, fault, and physical address. A full TLB replaces its least recently used entry. See the [paging example](../core/examples/paging.json). The HTTP endpoint `POST /api/simulate/paging` supplies the operation name.

## Page replacement

Set `op` to `replace` with `algorithm` (`fifo`, `lru`, `optimal`, or `clock`), `frames`, and a page `reference` array. The result includes each frame snapshot and a hit/fault summary. To compare frame counts, run the same request once per frame count.
