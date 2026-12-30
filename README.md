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

## Short demo

[Watch or download the 74-second Sprint 4 demo (MP4)](docs/sprint-4/memlab-sprint4-demo.mp4). The captioned walkthrough shows the public app, Saved Traces, the native allocator, and the live FIFO comparison.

## Architecture

```mermaid
flowchart TD
    Browser["1. Presentation · React dashboard and memory visualizers"]
    Web["2. Web delivery · Codespaces HTTPS and Nginx frontend"]
    API["3. Application API · Flask and Gunicorn"]
    Core["4. Simulation core · C++ CLI"]
    Data[("5. Persistence · MySQL")]
    Browser <-->|HTTPS and JSON| Web
    Web <-->|Proxied API requests| API
    API <-->|JSON over stdin and stdout| Core
    API <-->|Users, traces and simulation runs| Data
```

Nginx serves the browser interface and proxies API requests to Flask. Flask runs the C++ simulator as a subprocess and writes saved data directly to MySQL. Only the frontend web port is public.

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

![Live MemLab comparison showing 9 FIFO faults with three frames and 10 with four](docs/sprint-4/screenshots/belady-live.png)

The screenshot is from the public deployment. The displayed counts match both responses from the live Flask API and compiled C++ core.

## Sprint 4 evidence

- [Login screenshot](docs/sprint-4/screenshots/login.png)
- [Saved Traces screenshot](docs/sprint-4/screenshots/saved-traces.png)
- [Contiguous memory map screenshot](docs/sprint-4/screenshots/allocation.png)
- [Retrospective](docs/retros/sprint-4.md)
- [Replacement-engine cross-review](docs/sprint-4/replacement-review.md)
- [Team demo script](docs/sprint-4/demo-script.md)
- [Submission checklist](docs/sprint-4/submission-checklist.md)

## AI use

Codex assisted with the core integrations, tests, deployment setup, documentation, and architecture diagram. It also scripted the live browser capture and added captions to the demo. The screenshots and video show the running application, and the GitHub Actions logs record the build, smoke tests, and Valgrind results.
# MemLab — Memory Management Visualizer (v1.0)

**Operating Systems Lab (CC323L) · Fall 2026 · UMT Lahore**  
**Project P4:** Memory Management Visualizer | **Instructor:** Haroon Waheed

MemLab is an interactive, full-stack memory management visualizer powered by a Linux C/C++ OS core. It visualizes contiguous memory allocation, paging with TLB translation, and page replacement algorithms—including side-by-side proof of Belady's Anomaly.

- **Live Deployment:** `https://memlab-public-demo-gxw97p9wpjq72v56g-8080.app.github.dev/`
- **Demo Video (60–90s):** `<Add YouTube / Drive demo video link here>`
- **Sprint 4 Release Tag:** `v1.0`

---

## Team & Ownership

| Member | Scrum Master | OS Core Module (C/C++) | Backend & DB | Frontend & DevOps |
| :--- | :--- | :--- | :--- | :--- |
| **Abdul Sami Hanzla** | Sprint 1 | Contiguous Memory Allocator (First, Best, Worst, Next Fit) | Auth API (JWT/Sessions) & Allocation REST endpoints | Contiguous Memory Map UI & Live QA |
| **Muazzam** | Sprint 2 | Paging & TLB Translation Engine | Paging/TLB endpoints, timeouts & error handling | Paging & TLB UI & Belady's Anomaly server proof |
| **Muhammad Ali** | Sprint 3 | Page Replacement Engine (FIFO, LRU, Optimal, Clock) | DB schema (`Users`, `SavedTraces`, `SimulationRuns`), migrations, seed data & Replacement API | Page Replacement & Belady's UI, Architecture Diagram & Demo Video |
| **Abdul Rehman** | Sprint 4 | CLI/JSON IPC Wrapper (`stdin`/`stdout`), `Makefile`, Valgrind | OpenAPI/Postman docs & C/C++ unit tests in CI | Login/Saved Traces UI, Docker Compose, Cloud Deploy & Final README |

---

## 5-Layer Architecture

```mermaid
flowchart TB
    subgraph L5["Layer 5: Delivery, DevOps & Observability"]
        URL["Public Linux Host (v1.0)"]
        DC["Docker Compose (Frontend, API, DB)"]
        CI["GitHub Actions CI (Build, Unit Tests, Valgrind)"]
    end

    subgraph L4["Layer 4: Presentation Layer (Frontend UI)"]
        UI_R["Page Replacement & Belady's Comparison"]
        UI_A["Contiguous Map & Paging/TLB Views"]
        UI_T["Auth & Saved Traces Dashboard"]
    end

    subgraph L3["Layer 3: Application & API Layer"]
        REST["REST API (/api/simulate/*, Auth, Traces)"]
        VAL["Input Validation, Timeouts & SIGKILL Guard"]
    end

    subgraph L2["Layer 2: IPC & Bridge Layer"]
        IPC["CLI / JSON IPC Wrapper (stdin / stdout)"]
        SCHEMA["Request/Response Contract & Error Codes"]
    end

    subgraph L1["Layer 1: OS Core Layer (Linux C/C++)"]
        ALLOC["Contiguous Allocator (First/Best/Worst/Next Fit)"]
        PAGE["Paging & TLB Engine"]
        REPL["Page Replacement (FIFO, LRU, Optimal, Clock)"]
    end

    subgraph L0["Persistence (Backing Store)"]
        DB[("Relational DB: Users, SavedTraces, SimulationRuns")]
    end

    UI_R --> REST
    UI_A --> REST
    UI_T --> REST
    REST --> VAL
    VAL --> IPC
    IPC --> ALLOC
    IPC --> PAGE
    IPC --> REPL
    REST <--> DB
    DC --- UI_R
    DC --- REST
    DC --- DB
    CI -.-> IPC
    URL --- DC
```

