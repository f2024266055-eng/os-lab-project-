
Q: First/Best/Worst/Next Fit & fragmentation/coalescing?

A: First=first fit, Best=smallest, Worst=largest, Next=from last.

Internal=inside block, External=scattered holes.

Coalescing=merging adjacent free blocks.



Q: Logical to physical address & TLB?

A: page=addr/size, offset=addr%size, phys=frame*size+offset.

TLB caches recent mappings.

stubs.cpp still stubs op_alloc, op_paging, op_compare.



Q: Belady's Anomaly & IPC flow?

A: FIFO 3 frames=9 faults/3 hits, 4 frames=10 faults/2 hits (Valgrind 0 errors).

Flow: UI -> REST API -> JSON IPC (stdin/stdout) -> C/C++ core.

