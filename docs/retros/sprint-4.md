# Sprint 4 Retro - Abdul Sami Hanzla
- Done: build verified, Valgrind Belady 3 & 4 frames passed (0 errors), viva Q&A and demo script added
- Pending: live URL QA check, op_alloc/op_paging stubs in stubs.cpp, and missing teammate deliverables

## Scrum Master follow-up · Abdul Rehman

- Added the missing allocation and paging engines and wired them into the shared C++ executable, API and automated tests.
- Prepared the public Linux demo and added an HTTPS Compose test that records FIFO fault counts and captures actual application screens.
- Documented the protocol and deployment steps, recorded the replacement-engine cross-review, and added the final submission checklist.
- Published the [Linux Codespaces demo](https://memlab-public-demo-gxw97p9wpjq72v56g-8080.app.github.dev) on port 8080. Public HTTPS checks passed for account flows, trace persistence and isolation, and all three simulation endpoints. FIFO returned 9 faults with three frames and 10 with four.
- Added the short live walkthrough, five-layer architecture diagram and live Belady comparison screenshot to the README. The final release tag follows review, merge and team sign-off.
