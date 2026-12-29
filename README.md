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

