# Page-replacement cross-review

Reviewed `core/src/replace.cpp`, its API adapter in `backend/app.py`, and the C++ tests. FIFO updates its timestamp only when a page is loaded. LRU updates it on hits as well. Optimal scans for the farthest next use, and Clock clears reference bits during its sweep before selecting a victim. Frame slots are initialized before simulation, inputs are bounded, and the reference array is freed after the response is built.

The FIFO regression test checks 9 faults with three frames and 10 with four. The independent model covers all four policies, and the API smoke test checks the same FIFO fault counts through the compiled core.

One documentation fix was needed. The core refers to the protocol for its result shape, so this change adds the missing [protocol reference](../PROTOCOL.md). The optional `compare` command is still reserved. The API and evidence compare two replacement requests using the same reference string.
