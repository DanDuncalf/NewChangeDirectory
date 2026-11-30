# Agent Status

## Current Status

NewChangeDirectory is a mature cross-platform CLI directory navigation tool with scanning, fuzzy search, shell wrappers, history/groups, optional resident service/shared memory, agent-mode JSON commands, and an MCP server.

The project appears beyond MVP. Current risk is release confidence for this checkout: `test.results` records 1722 tests run, 1719 passed, 3 failed, and the worktree has active changes around matcher/rescan/service diagnostics.

## MVP Definition

Installable NCD packages that let users scan/rescan directories, jump via wrappers, search with fuzzy ranking, use the interactive selector, maintain history/groups, work on Windows and Linux/WSL, and pass the official build/test gate with zero failures.

## Next Tasks

1. Re-run official validation with WSL available: `python test/generate_report.py`.
2. Fix or triage the three current unit failures in `test.results`.
3. Decide whether current rescan progress and service diagnostic changes belong in the next release.
4. Finish or defer `PLAN_rescan_progress.md`.
5. Validate packaged 1.6.0 artifacts with smoke installs.
6. Fix release metadata placeholders before public package publishing.

## Work To MVP

M if the failures are localized; L if rescan IPC progress streaming is required for the next MVP/release.

## Shared Tools

NCD can use `image-eval` and `hwndvision` for TUI/installer visual checks. NCD can also become a shared code-navigation backend for sibling agents through its agent mode and MCP server.

