# MemLab Memory Management Visualiser

MemLab demonstrates contiguous allocation, address translation with a TLB, and page replacement. A Flask API passes JSON requests over standard input to a single C++ executable. Students can sign in and save page reference strings in MySQL.

## Run locally

```sh
docker compose up --build --wait
```

Open [MemLab](http://localhost:8080) and create an account to use Saved Traces. Stop the stack with `docker compose down`. The database volume persists. The [OpenAPI spec](docs/openapi.json) is also served at [localhost:8080/openapi.json](http://localhost:8080/openapi.json).

## Run on Linux

[Open the public MemLab demo](https://memlab-public-demo-gxw97p9wpjq72v56g-8080.app.github.dev). The app runs on Linux in GitHub Codespaces, and the URL works while the Codespace is active.

The included dev container runs MemLab in GitHub Codespaces and forwards port 8080. A public forwarded port provides an HTTPS URL for a classroom demo while the Codespace is running. The [deployment guide](docs/sprint-4/deployment.md) also covers a continuously running Linux server.

## Core and tests

```sh
make -C core
core/build/memlab < core/examples/allocation.json
core/build/memlab < core/examples/paging.json
core/build/memlab < core/examples/replace_belady_3frames.json
make -C core test
make -C core valgrind
```

The core supports First, Best, Worst and Next Fit, page-table translation with an LRU TLB, and FIFO, LRU, Optimal and Clock replacement. See the [JSON protocol](docs/PROTOCOL.md) for request formats, errors, and frame exhaustion.

## Belady’s anomaly

The public Linux smoke test sent the reference string `1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5` through Flask to the compiled C++ engine. The [GitHub Actions HTTPS run](https://github.com/f2024266055-eng/os-lab-project-/actions/runs/52576520361) reproduced the same results.

| FIFO frame count | Page faults | Page hits |
| --- | ---: | ---: |
| 3 | 9 | 3 |
| 4 | 10 | 2 |

Adding a fourth frame causes one more page fault under FIFO. The [verification workflow](.github/workflows/core-ci.yml) tests the counts and captures the login and Saved Traces screens from an isolated Linux stack.

## Sprint 4 evidence

- [Login screenshot](docs/sprint-4/screenshots/login.png)
- [Saved Traces screenshot](docs/sprint-4/screenshots/saved-traces.png)
- [Contiguous memory map screenshot](docs/sprint-4/screenshots/allocation.png)
- [Retrospective](docs/retros/sprint-4.md)
- [Replacement-engine cross-review](docs/sprint-4/replacement-review.md)
- [Team demo script](docs/sprint-4/demo-script.md)
- [Submission checklist](docs/sprint-4/submission-checklist.md)

## AI use

Codex assisted with the core integrations, tests, deployment setup, and documentation. The GitHub Actions logs record the build, smoke tests, and Valgrind results.
