---
label: "statistics-reporting-tests"
kind: "testing"
title: "Offline Statistics reporting regression"
scope: ["src/diagnostics/Statistics.hpp","tests/shot_attribution.cpp","tests/run_tests.ps1","tests/runtime_diagnostics.cpp"]
anchors: []
created: "2026-12-12T11:07:28.649Z"
origin: "ai"
by: "coder"
---

## Which tests, and how to pick them

## Commands

- Run in PowerShell: & .\tests\run_tests.ps1 -Only shot_attribution,runtime_diagnostics. Do not pass the comma list through powershell -File (it becomes one string and selects no tests). If clang-cl is absent from process PATH, discover the installed VS LLVM x64/bin directory and prepend it to $env:PATH for this process only. Outputs belong in build/tests; no Release build or live game is needed. <!-- {"id":"i8ce0a2","origin":"ai","by":"coder","at":"2026-12-12T11:07:28.649Z"} -->

## Where the tests live

## Locks and load

## Checks that cannot pass here

## How to prove a fix

## Known failures and traps

- shot_attribution extracts and executes actual Statistics formatters, incoming-event handlers, legacy-angle lookup, attribution table lookup, and the anti-aim table-print block. It uses allocated fixture memory at the existing fixed addresses. State-now formatting, movement/arm selection inputs, freestand evaluation, names, speed history and log sinks are stubs; live engine integration, full Get_Statistics and log-file I/O are not covered. Exact output checks cover numeric/none arms, cached hurt-to-death attribution, cached age 0/250/1500 ms and stale/future/alive/null fallbacks. Before the reporting-label fix: 45 formatting assertions failed; after: both focused tests passed. <!-- {"id":"i5ff2ff","origin":"ai","by":"coder","at":"2026-12-12T11:08:38.294Z"} -->

<!-- history
{"id":"rffd8fb","at":"2026-12-12T11:07:28.649Z","origin":"ai","by":"coder","reason":"Read existing harness and testing memory; discovered installed VS 2022 LLVM x64/bin compiler is not on process PATH.","op":"create","after":"Offline Statistics reporting regression"}
{"id":"rd77366","at":"2026-12-12T11:07:28.649Z","origin":"ai","by":"coder","reason":"Read existing harness and testing memory; discovered installed VS 2022 LLVM x64/bin compiler is not on process PATH.","op":"add","section":"commands","itemId":"i8ce0a2","after":"Run in PowerShell: & .\\tests\\run_tests.ps1 -Only shot_attribution,runtime_diagnostics. Do not pass the comma list through powershell -File (it becomes one string and selects no tests). If clang-cl is absent from process PATH, discover the installed VS LLVM x64/bin directory and prepend it to $env:PATH for this process only. Outputs belong in build/tests; no Release build or live game is needed."}
{"id":"r02b2f2","at":"2026-12-12T11:08:38.294Z","origin":"ai","by":"coder","reason":"Document the actual executed paths and fixture limits established while adding reporting regressions.","op":"add","section":"known","itemId":"i5ff2ff","after":"shot_attribution extracts and executes actual Statistics formatters, incoming-event handlers, legacy-angle lookup, attribution table lookup, and the anti-aim table-print block. It uses allocated fixture memory at the existing fixed addresses. State-now formatting, movement/arm selection inputs, freestand evaluation, names, speed history and log sinks are stubs; live engine integration, full Get_Statistics and log-file I/O are not covered. Exact output checks cover numeric/none arms, cached hurt-to-death attribution, cached age 0/250/1500 ms and stale/future/alive/null fallbacks. Before the reporting-label fix: 45 formatting assertions failed; after: both focused tests passed."}
-->
