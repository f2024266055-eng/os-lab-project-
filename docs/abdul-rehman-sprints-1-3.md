# Abdul Rehman · Sprints 1–3

Build and run the local stack with `docker compose up --build --wait`. Open [MemLab](http://localhost:8080), create an account, and use **Saved traces** to add, edit, or delete a page reference string. Use `docker compose down` to stop the stack. The database persists in the named volume.

## Sprint 1

The C++ CLI and replacement engine come from the repository's Sprint 1 archive. Build with `make -C core` and run `core/build/memlab < core/examples/replace_clock.json`. The CLI accepts one JSON request on standard input and writes one JSON response on standard output. Exit codes are 0 for success, 1 for a request error, and 2 for an internal or I/O error.

`replace` runs FIFO, LRU, Optimal, or Clock. The Sprint 4 follow-up implements the previously pending `alloc` and `paging` engines and links all three in the same executable. The optional `compare` command remains reserved. See the [JSON protocol](PROTOCOL.md) for the operation contracts.

## Sprint 2

The [OpenAPI specification](openapi.json) describes the APIs served by Compose and is also available at [localhost:8080/openapi.json](http://localhost:8080/openapi.json). Set `save_run` to `false` to call the replacement endpoint without a session.

Run `make -C core test` for unit tests, CLI tests, and a cross-check of replacement results. The Sprint 4 follow-up adds algorithm assertions for the four allocation policies, coalescing, page-table translation, TLB replacement, and frame exhaustion. Run `make -C core valgrind` on Linux for leak checks. Both commands run in the pull-request workflow.

## Sprint 3

Compose builds a frontend served by Nginx, a Flask backend with the C++ binary, and MySQL with the team's schema and seed data. The dashboard uses a signed session cookie and stores traces under the signed-in user. The Compose backend adapts the C++ responses to the Flask API. The dashboard links to the memory map and page-replacement screens, and the OpenAPI spec describes the allocator and paging routes.

Set `MEMLAB_PORT` to change the local port. Set `MEMLAB_SECRET_KEY` to keep sessions valid across backend container restarts. When omitted, the backend generates a fresh key at startup. Use a new account for the dashboard because the existing SQL seeds contain placeholder password hashes.
