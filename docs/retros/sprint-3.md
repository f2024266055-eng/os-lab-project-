# Sprint 3 Retrospective — MemLab (CC323L)

**Sprint:** Sprint 3 (Week 3) — Complete Frontend & Docker Compose Stack  
**Scrum Master:** Muhammad Ali  
**Tag:** `v0.3`  
**Date:** Fall 2026  

---

## 1. Sprint 2 Retrospective Action Item Follow-Up
- **Action Item Carried Forward:** Enforce PR code reviews with green GitHub Actions CI before merging any branch into `main`.
- **Status:** Completed — all Sprint 3 frontend and Docker PRs passed CI checks and received peer review prior to merge.

## 2. What Went Well
- Successfully built the interactive **Page Replacement & Belady's Anomaly** visualizer with animated step-by-step frame transitions, hit/fault counters, and side-by-side frame comparison.
- Added reference-string file upload (`.txt`/`.csv`) alongside manual input, plus clear loading, empty, and error states.
- Connected frontend screens cleanly to the REST API and containerized the full stack via `docker-compose.yml`.

## 3. What Didn't Go Well / Blockers
- Minor delay syncing exact JSON snapshot keys between the C OS core (`frame snapshots`, `hit/fault` flags) and the frontend matrix renderer.
- Large reference strings initially caused horizontal overflow in the comparison table on smaller screens.

## 4. Action Items for Sprint 4
- **Owner:** Muhammad Ali — Record and edit the 60–90 second demo video showcasing live Belady's Anomaly proof and C OS core execution.
- **Owner:** Entire Team — Freeze UI changes early in Week 4 so deployment, README benchmarks, and viva cross-reviews stay on schedule.
