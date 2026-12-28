# Changelog

## [0.41.0] - 28 Dec 2026

- SQLite and Mutation Testing Elements reports now include the test program that killed a mutant, use `--test-id` to give it a custom name (by [@ligurio](https://github.com/ligurio)) [#1239](https://github.com/mull-project/mull/issues/1239) [#1251](https://github.com/mull-project/mull/pull/1251)
- SQLite reports and explicit `--cache-path` caches created by older versions are no longer accepted and must be recreated [#1251](https://github.com/mull-project/mull/pull/1251)
- `mull-ignore` comments now allow text after the mutators (by [@jbensondev](https://github.com/jbensondev)) [#1252](https://github.com/mull-project/mull/pull/1252)
- Calls inside `try` blocks or in the scope of objects with destructors are now mutated when exceptions are enabled [#1250](https://github.com/mull-project/mull/pull/1250)
- Fixed false survivors in call mutations when the call has temporary arguments [#1248](https://github.com/mull-project/mull/issues/1248) [#1249](https://github.com/mull-project/mull/pull/1249)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-12-23..2026-12-28)

## [0.40.0] - 23 Dec 2026

- Improved performance of mutated programs: each mutant now calls `getenv` only once (by [@sansblues](https://github.com/sansblues)) [#1245](https://github.com/mull-project/mull/pull/1245)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-12-14..2026-12-23)

## [0.39.2] - 14 Dec 2026

- Fixed covered mutants inside `switch` statements being reported as Not Covered [#1240](https://github.com/mull-project/mull/issues/1240) [#1242](https://github.com/mull-project/mull/pull/1242)
- Improved template handling in `mull-rewriter` [#1234](https://github.com/mull-project/mull/pull/1234)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-11-19..2026-12-14)

## [0.39.1] - 19 Nov 2026

- Fixed a crash in junk detection when a translation unit uses a precompiled header (by [@xolom](https://github.com/xolom)) [#1230](https://github.com/mull-project/mull/pull/1230)

## [0.39.0] - 19 Nov 2026

- Added caching of mutation results, see [Cache and Continuity](https://mull-project.com/guides/cache-and-continuity/) [#1133](https://github.com/mull-project/mull/issues/1133) [#1225](https://github.com/mull-project/mull/pull/1225) [#1228](https://github.com/mull-project/mull/pull/1228)
- Fixed mutants in templates being dropped [#1226](https://github.com/mull-project/mull/issues/1226) [#1227](https://github.com/mull-project/mull/pull/1227)
- Default member initializers are now mutated [#1227](https://github.com/mull-project/mull/pull/1227)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-11-12..2026-11-19)

## [0.38.0] - 12 Nov 2026

‼️ Cloudsmith bandwidth is exhausted again, use packages from [GitHub Releases](https://github.com/mull-project/mull/releases/latest) for installation, [see more details](https://mull-project.com/getting-started/installation/#cloudsmith-bandwidth-limit).

- RHEL packages now use LLVM 22 [#1221](https://github.com/mull-project/mull/pull/1221)
- Added a new package `mull-extras-N` which contains `mull-instrument-N` and `mull-rewriter-N` [#1223](https://github.com/mull-project/mull/pull/1223)
- Added `mull-rewriter`, which produces mutants at the source level [#958](https://github.com/mull-project/mull/issues/958) [#1218](https://github.com/mull-project/mull/pull/1218)
- Added `mutationRanges` filter to mutate only the listed lines [#1132](https://github.com/mull-project/mull/issues/1132) [#1215](https://github.com/mull-project/mull/pull/1215)
- Added `gitDiffPaths` to restrict the git diff filter to given paths (by [@xolom](https://github.com/xolom)) [#1214](https://github.com/mull-project/mull/pull/1214)
- Added `--ide-reporter-show-patches` to show a patch for each mutant in the IDE reporter [#958](https://github.com/mull-project/mull/issues/1132) [#1217](https://github.com/mull-project/mull/pull/1217)
- Fixed some performance issues [#1220](https://github.com/mull-project/mull/pull/1220)
- Fixed some undetectable and incorrect mutants  [#1219](https://github.com/mull-project/mull/pull/1219) [#1222](https://github.com/mull-project/mull/pull/1222)
- Fixed call replacement in patches [#1222](https://github.com/mull-project/mull/pull/1222)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-11-03..2026-11-12)

## [0.37.0] - 02 Nov 2026

‼️ Cloudsmith bandwidth is exhausted again, use packages from [GitHub Releases](https://github.com/mull-project/mull/releases/latest) for installation, [see more details](https://mull-project.com/getting-started/installation/#cloudsmith-bandwidth-limit).

- Added missing debug info [#1138](https://github.com/mull-project/mull/issues/1138) [#1211](https://github.com/mull-project/mull/pull/1211)
- Empty brace initializers (`T x{}`) are no longer mutated [#1137](https://github.com/mull-project/mull/issues/1137) [#1212](https://github.com/mull-project/mull/pull/1212)
- Fixed `Could not find dynamic library` warnings on Linux [#1024](https://github.com/mull-project/mull/issues/1024) [#1209](https://github.com/mull-project/mull/pull/1209)
- Fixed git-diff filter missing new files [#1210](https://github.com/mull-project/mull/pull/1210)
- Fixed `mull-runner` hanging on timeouts when tests run under a wrapper: timeouts now kill the whole process group [#1210](https://github.com/mull-project/mull/pull/1210)
- Fixed a rare data race in mutant search [#1210](https://github.com/mull-project/mull/pull/1210)
- Fixed `--strict` to work on command line [#1210](https://github.com/mull-project/mull/pull/1210)
- Fixed a few more minor issues [#1210](https://github.com/mull-project/mull/pull/1210)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-10-29..2026-11-02)

## [0.36.0] - 29 Oct 2026

- Introduced LLVM-version agnostic `mull-runner` and `mull-reporter`. `mull-runner-N` and `mull-reporter-N` are deprecated and will be removed in a future release [#1205](https://github.com/mull-project/mull/pull/1205)
- Fixed `cxx_assign_const` and `cxx_init_const` to avoid equivalent mutants: instead of emitting `42` they now flip lsb [#1191](https://github.com/mull-project/mull/issues/1191) [#1142](https://github.com/mull-project/mull/issues/1142) [#1206](https://github.com/mull-project/mull/pull/1206)
- Split `cxx_replace_scalar_call` into `cxx_replace_scalar_call_zr` and `cxx_replace_scalar_call_nz` replacing the calls with a zero and non-zero values [#1186](https://github.com/mull-project/mull/issues/1186) [#1206](https://github.com/mull-project/mull/pull/1206)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-10-25..2026-10-29)

## [0.35.0] - 25 Oct 2026

- Added LLVM 23 support (macOS) [#1199](https://github.com/mull-project/mull/pull/1199)
- Added LLVM 22 packages for macOS, Ubuntu 26.04, and Debian 13 [#1198](https://github.com/mull-project/mull/pull/1198)
- Removed support for LLVM 13, 14, and 15, and dropped Ubuntu 22.04 packages [#1201](https://github.com/mull-project/mull/pull/1201)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-10-18..2026-10-25)

## [0.34.2] - 17 Oct 2026

- Fix coverage filter when not all objects have coverage (by [@hannah-computer](https://github.com/hannah-computer)) [#1194](https://github.com/mull-project/mull/pull/1194)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-09-14..2026-10-17)

## [0.34.1] - 13 Sep 2026

- RHEL now targets LLVM 21 [#1169](https://github.com/mull-project/mull/pull/1169)
- LLVM 21 package for macOS is back [#1169](https://github.com/mull-project/mull/pull/1169)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-05-13..2026-09-13)

## [0.34.0] - 12 May 2026

- Added a new standalone `mull-instrument` tool for cases when LLVM plugin is not available (by [Chris Cotter](https://github.com/ccotter)) [#1185](https://github.com/mull-project/mull/pull/1185)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-04-12..2026-05-12)

## [0.33.0] - 11 Apr 2026

- Fixed a deadlock caused by large `stdout`/`stderr` (by [Chris Cotter](https://github.com/ccotter)) [#1183](https://github.com/mull-project/mull/pull/1183)
- Added a new option to improve concurrent writing of SQLite reports [#1181](https://github.com/mull-project/mull/pull/1181) [#1135](https://github.com/mull-project/mull/issues/1135)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-04-06..2026-04-11)

## [0.32.0] - 05 Apr 2026

Mull has a new web home https://mull-project.com

- Added Sarif Reporter [#1178](https://github.com/mull-project/mull/pull/1178) [#953](https://github.com/mull-project/mull/issues/953)
- New guide on Sarif/Code Scanning integration: https://mull-project.com/guides/github-code-scanning/

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-03-29..2026-04-05)

## [0.31.1] - 28 Mar 2026

- Fixed extra logging from the plugin [#1174](https://github.com/mull-project/mull/pull/1174)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-03-26..2026-03-28)

## [0.31.0] - 25 Mar 2026

- Added support for LLVM 21 and 22, and precompiled packages for Ubuntu 26.04 [#1165](https://github.com/mull-project/mull/pull/1165) [#1168](https://github.com/mull-project/mull/pull/1168)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-03-19..2026-03-25)

## [0.30.0] - 18 Mar 2026

- Updated docs for incremental testing [#1153](https://github.com/mull-project/mull/pull/1153)
- Added Debian packages [#1154](https://github.com/mull-project/mull/pull/1154)
- Updated config docs, now all the config options are available under a single documentation page [#1155](https://github.com/mull-project/mull/pull/1155)
- Added experimental support for Homebrew packages [#1159](https://github.com/mull-project/mull/pull/1159)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2026-01-30..2026-03-18)

## [0.29.0] - 29 Jan 2026

- ‼️ Fixed a very old multithreading related bug leading to crashes and inconsistent results (once in a while) [#1064](https://github.com/mull-project/mull/issues/1064) [#1083](https://github.com/mull-project/mull/issues/1083) [#1149](https://github.com/mull-project/mull/pull/1149)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2025-10-28..2026-01-29)

## [0.28.0] - 27 Jan 2026

- Added LLVM 20 support (by [rjaegers](https://github.com/rjaegers)) [#1143](https://github.com/mull-project/mull/pull/1143)
- RHEL updated to LLVM 20 [#1129](https://github.com/mull-project/mull/pull/1129)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2025-10-25..2026-01-27)

## [0.27.1] - 24 Oct 2025

### Fixed

- Broken deb package architecture [#1127](https://github.com/mull-project/mull/issues/1127) [#1128](https://github.com/mull-project/mull/pull/1128)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2025-10-20..2025-10-24)

## [0.27.0] - 19 Oct 2025

### Added

- new tutorial: [Generate Patches](https://mull.readthedocs.io/en/0.27.0/tutorials/GeneratePatches.html) [#1100](https://github.com/mull-project/mull/pull/1100)
- Red Hat packages [#1120](https://github.com/mull-project/mull/pull/1120)
- LLVM 19 support (by [vengaer](https://github.com/vengaer)) [#1099](https://github.com/mull-project/mull/pull/1099) [#1109](https://github.com/mull-project/mull/pull/1109)

### Removed

- unstable/broken mutators:
  - Scalar Value Mutator [#1109](https://github.com/mull-project/mull/pull/1109)
  - Logical And/Or mutators [#1115](https://github.com/mull-project/mull/pull/1115)

### Fixed

- bug in a source code mutations filter [#1114](https://github.com/mull-project/mull/pull/1114) [#1107](https://github.com/mull-project/mull/issues/1107)
- a crash in the experimental AST frontend [#1119](https://github.com/mull-project/mull/pull/1119)

### Changed

- Switched to [Bazel](https://bazel.build) [#1097](https://github.com/mull-project/mull/pull/1097) [#1111](https://github.com/mull-project/mull/pull/1111)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2025-04-06..2025-10-19)

## [0.26.1] - 06 Apr 2025

- Fixed potential concurrency issue [#1094](https://github.com/mull-project/mull/pull/1094)

## [0.26.0] - 04 Apr 2025

- Added a way to disable mutation using source code annotations [#791](https://github.com/mull-project/mull/issues/791) [#1092](https://github.com/mull-project/mull/pull/1092)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2025-03-02..2025-04-04)

## [0.25.0] - 01 Mar 2025

- Fixed a bug/crash in the new `mull-reporter` (by [tvoskui](https://github.com/tvoskui)) [#1086](https://github.com/mull-project/mull/issues/1086) [#1087](https://github.com/mull-project/mull/pull/1087)
- The original check run is now reports an error instead of a warning in case of failure [#1080](https://github.com/mull-project/mull/pull/1080)
- Added precompiled `arm64` Ubuntu packages [#1084](https://github.com/mull-project/mull/pull/1084)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2024-12-19..2025-03-01)

## [0.24.0] - 18 Dec 2024

- Added LLVM 18 support [#1061](https://github.com/mull-project/mull/pull/1061)
- Introduced `mull-reporter` to handle multiple test targets and offline analysis [#1072](https://github.com/mull-project/mull/pull/1072)
- Fixed ubuntu packages (missing `libclang-cpp` dependency) [#1063](https://github.com/mull-project/mull/pull/1063) [#1043](https://github.com/mull-project/mull/issues/1043)
- Switched from Ansible to Codespaces/devcontainers to ease development environment setup: [docs](https://mull.readthedocs.io/en/0.24.0/HackingOnMull.html)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2024-07-16..2024-12-18)


## [0.23.0] - 15 Jul 2024

- New CLI option `--mutation-score-threshold` (by [mpownby](https://github.com/mpownby)) [#1045](https://github.com/mull-project/mull/pull/1052)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2024-05-28..2024-07-15)

## [0.22.0] - 27 May 2024

- LLVM 17 support (by [rjaegers](https://github.com/rjaegers)) [#1045](https://github.com/mull-project/mull/pull/1045)
- Packages for Ubuntu 24.04 (by [rjaegers](https://github.com/rjaegers)) [#1048](https://github.com/mull-project/mull/pull/1048)
- Better support for universal binaries on macOS [#1038](https://github.com/mull-project/mull/pull/1038)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2023-07-01..2024-05-27)

## [0.21.1] - 30 Jun 2023

- No real changes, just added Ubuntu 22.04 packages [#1015](https://github.com/mull-project/mull/pull/1015)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2023-06-03..2023-06-30)

## [0.21.0] - 02 Jun 2023

- Fixed wrong diff generation [#1025](https://github.com/mull-project/mull/issues/1025) [#1023](https://github.com/mull-project/mull/issues/1023)
- Fixed GitHub annotations for relative paths [#1028](https://github.com/mull-project/mull/pull/1028) [#738](https://github.com/mull-project/mull/issues/738)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2023-01-18..2023-06-02)

## [0.20.0] - 17 Jan 2023

🚨 Breaking change: Mull now exits with an error if mutants survive. Use `--allow-surviving` to preserve old behavior.

- Exit with error if mutants survive (by [Vilhelm Engström](https://github.com/vengaer)) [#1017](https://github.com/mull-project/mull/pull/1017)
- Removed LLVM 10, added LLVM 15 [#1014](https://github.com/mull-project/mull/pull/1014)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-08-29..2023-01-17)

## [0.19.0] - 28 Aug 2022

- Removed LLVM 9 support [#1009](https://github.com/mull-project/mull/pull/1009)
- Added LLVM 14 support [#1007](https://github.com/mull-project/mull/pull/1007)
- Added explicit support page [#1010](https://github.com/mull-project/mull/pull/1010)
- Deprecated `all` group (replaced with `cxx_all`) [#1008](https://github.com/mull-project/mull/pull/1008)

- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-05-06..2022-08-28)

## [0.18.0] - 05 May 2022

- Fixed a phi-node miscompilation caused by `cxx_logical_and_to_or` and `cxx_logical_or_to_and` [#994](https://github.com/mull-project/mull/pull/994) [#998](https://github.com/mull-project/mull/pull/998)
- Improved diagnostics to track and workaround miscompilations [#1000](https://github.com/mull-project/mull/pull/1000)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-03-18..2022-05-05)

## [0.17.1] - 17 Mar 2022

- Fixed a bug when reporters crash if a source file cannot be opened [#991](https://github.com/mull-project/mull/pull/991)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-03-10..2022-03-17)

## [0.17.0] - 09 Mar 2022

🚨 With this release, the `mull-cxx` tool is [removed](https://github.com/mull-project/mull/pull/984).

- Fixed 'inconsistency in registered CommandLine options' when building against certain configs of LLVM [#983](https://github.com/mull-project/mull/pull/983)
- Removed `mull-cxx` [#984](https://github.com/mull-project/mull/pull/984)
- Simplified database schema for SQLite reporter [#987](https://github.com/mull-project/mull/pull/987)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-02-21..2022-03-09)

## [0.16.0] - 21 Feb 2022

- Added a workaround to not miscompile functions that use variadic arguments [#977](https://github.com/mull-project/mull/pull/977) [#978](https://github.com/mull-project/mull/issues/978)
- Fixed an issue when `mull-ir-frontend` could not find Clang's headers (such as `stdarg.h`) [#979](https://github.com/mull-project/mull/pull/979)
- `mull-runner` uses code coverage automatically [#971](https://github.com/mull-project/mull/pull/971) [#967](https://github.com/mull-project/mull/pull/967)
- Added tutorials on CMake and Makefile integration [#980](https://github.com/mull-project/mull/pull/980)
- `mull-ir-frontend` and `mull-runner` share the config [#972](https://github.com/mull-project/mull/pull/972)
- Added more debugging facilities [#975](https://github.com/mull-project/mull/pull/975) [#976](https://github.com/mull-project/mull/pull/976)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-02-01..2022-02-20)

## [0.15.1] - 31 Jan 2022

- Added a workaround to not miscompile functions that use "jump-tables" [#963](https://github.com/mull-project/mull/pull/963)
- Added module verification [#964](https://github.com/mull-project/mull/pull/964)
- Added more debugging facilities [#962](https://github.com/mull-project/mull/pull/962)
- Mull is using itself for testing [#952](https://github.com/mull-project/mull/pull/952)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2022-01-21..2022-01-31)

## [0.15.0] - 20 Jan 2022

🚨 With this release, the `mull-cxx` tool is [deprecated](https://github.com/mull-project/mull/issues/945) and will be removed in the future.

Mull switches to the new model - compiler plugin called [Mull IR Frontend](https://github.com/mull-project/mull/pull/938).
[The tutorial](https://mull.readthedocs.io/en/0.15.0/tutorials/HelloWorld.html) showing how to use it was updated.

- Introduce Mull IR Frontend [#938](https://github.com/mull-project/mull/pull/938)
- Introduce YAML-based configuration [#934](https://github.com/mull-project/mull/pull/934)
- Drop LLVM 7 [#936](https://github.com/mull-project/mull/pull/936)
- Drop LLVM 8 [#942](https://github.com/mull-project/mull/pull/942)
- Fix a bug in `mull-runner` with duplicated mutants from templates [#940](https://github.com/mull-project/mull/pull/940)
- Fix a bug with junk detection when the code is located in symlinked folders [#943](https://github.com/mull-project/mull/pull/943)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-12-21..2022-01-20)

## [0.14.0] - 20 Dec 2021

- Mutants are now also extracted from dependent dynamic libraries [#903](https://github.com/mull-project/mull/issues/903) [#931](https://github.com/mull-project/mull/pull/931)
- Fixed linking by deferring object code lowering to external compiler instead of using (mostly) incorrect defaults [#929](https://github.com/mull-project/mull/pull/929)
- Added warning if number of workers specified exceeds available CPU cores (by [Matthias Bilger](https://github.com/m42e)) [#928](https://github.com/mull-project/mull/pull/928)
- Most of the Ubuntu packages now built against the official LLVM/Clang instead of precompiled ones [#926](https://github.com/mull-project/mull/pull/926)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-11-24..2021-12-18)

## [0.13.0] - 23 Nov 2021

This release happens solely due to [m42e](https://github.com/m42e)'s efforts. Thank you, Matthias!

- Added patch reporter (by [Matthias Bilger](https://github.com/m42e)) [#911](https://github.com/mull-project/mull/pull/911) [#587](https://github.com/mull-project/mull/issues/587)
- Added GithubAnnotations reporter (by [Matthias Bilger](https://github.com/m42e)) [#917](https://github.com/mull-project/mull/pull/917) [#738](https://github.com/mull-project/mull/issues/738)
- `Elements` and `SQLite` reports now include information about the Mull invocation (by [Matthias Bilger](https://github.com/m42e)) [#921](https://github.com/mull-project/mull/pull/921) [#920](https://github.com/mull-project/mull/issues/920)
- Code coverage now cuts off more unreachable mutants (by [Matthias Bilger](https://github.com/m42e)) [#923](https://github.com/mull-project/mull/pull/923)
- Fixed a bug with child-process handling causing incorrect test results (by [Matthias Bilger](https://github.com/m42e)) [#915](https://github.com/mull-project/mull/pull/915)
- Fixed a bug when Mull terminates when invalid regex passed to filters (by [Matthias Bilger](https://github.com/m42e)) [#918](https://github.com/mull-project/mull/pull/918) [#845](https://github.com/mull-project/mull/issues/845)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-10-23..2021-11-23)

## [0.12.0] - 23 Oct 2021

**Important note**: The `mull` package is now replaced with a separate package for each
supported LLVM version, e.g. `mull-8`, `mull-13`, etc.
**The `mull` package won't be updated!**

**Important note**: The binaries `mull-cxx` and `mull-runner` are now named after
the corresponding LLVM version, e.g. `mull-cxx-8`, `mull-runner-13`, etc.

- Publish mull-${LLVM_VERSION} package instead of mull package [904](https://github.com/mull-project/mull/pull/904)
- Include LLVM version into the package/binary name [904](https://github.com/mull-project/mull/pull/904)
- Added LLVM 13 support [#905](https://github.com/mull-project/mull/pull/905)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-08-27..2021-10-23)

## [0.11.2] - 26 Aug 2021

- Fixed segfault caused by a data race (by [Matthias Bilger](https://github.com/m42e)) [#895](https://github.com/mull-project/mull/pull/895)

## [0.11.1] - 04 Aug 2021

- Switched to `main` instead of `master` for the main branch [#892](https://github.com/mull-project/mull/pull/892)
- Added LLVM 12 support [#886](https://github.com/mull-project/mull/pull/886)
- Dropped debug output from `mull-runner` [#889](https://github.com/mull-project/mull/pull/889)
- Fixed a bug leading to non-deterministic results [#890](https://github.com/mull-project/mull/pull/890) [#891](https://github.com/mull-project/mull/pull/891)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-06-14..2021-08-04)

## [0.11.0] - 13 Jun 2021

**Important note**: AST-based mutations are [in the works](https://github.com/mull-project/mull/issues/867),
but not yet available in the pre-built packages.

- Fixed a bug when mutants may be eliminated from the mutated program (by [Yuta Saito](https://github.com/kateinoigakukun)) [863](https://github.com/mull-project/mull/pull/863)
- Fixed a bug when `test-program` vs `./test-program` changed Mull behavior [868](https://github.com/mull-project/mull/pull/868)
- Fixed a multi-threading-related bug [865](https://github.com/mull-project/mull/pull/865)
- Mull uses `grep -E` compatible regular expressions [850](https://github.com/mull-project/mull/pull/850)
- Introduced `mull-runner` [854](https://github.com/mull-project/mull/pull/854)
- Incremental mutation testing using `git diff` filter [#833](https://github.com/mull-project/mull/pull/833)
- Dropped the package size by ~3.5-4Mb [884](https://github.com/mull-project/mull/pull/884)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-03-08..2021-06-13)

## [0.10.0] - 07 Mar 2021

**Important note**: Bintray is shutting down, so Mull moved to [Cloudsmith](https://cloudsmith.io/~mull-project/repos/)!

- Fixed bug with incorrect mutation of intrinsics (by [Yuta Saito](https://github.com/kateinoigakukun)) [#libirm/24](https://github.com/mull-project/libirm/pull/24)
- Fixed bug with losing calling conventions (by [Yuta Saito](https://github.com/kateinoigakukun)) [#834](https://github.com/mull-project/mull/pull/834)
- Fixed bug with incorrect locations of mutants in the header files [837](https://github.com/mull-project/mull/pull/837)
- Deduplicate mutants coming from inlined functions/templates [#829](https://github.com/mull-project/mull/pull/829)
- Add support for not covered mutants [831](https://github.com/mull-project/mull/pull/831)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2021-01-08..2021-03-07)

## [0.9.0] - 07 Jan 2021

**Important note**: this release is a breaking change!

We decided to [move away from JIT](https://github.com/mull-project/mull/issues/798)
and because of that Mull's API has changed.
Make sure you go though the first three [tutorials](https://mull.readthedocs.io/en/latest/Tutorials.html)
to see the difference.

Actual changelog:

- Moved to Discord from Slack: [Join Us There](https://discord.gg/Hphp7dW)
- Added LLVM 11 support [789](https://github.com/mull-project/mull/pull/789)
- Added Ubuntu 20 support [789](https://github.com/mull-project/mull/pull/789)
- Moved away from JIT [#798](https://github.com/mull-project/mull/issues/798)
- Removed explicit test framework support [814](https://github.com/mull-project/mull/pull/814)
- Special thanks goes to [Joakim Nohlgård](https://github.com/gebart) for bringing Boost test framework support, which is now unfortunately gone [#746](https://github.com/mull-project/mull/pull/746)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2020-10-14..2021-01-07)

## [0.8.0] - 14 Oct 2020

- Implemented mutators for (almost) all C++ expressions [#577](https://github.com/mull-project/mull/issues/577)
- Print total execution time (regression) [#741](https://github.com/mull-project/mull/pull/741)
- Allow combined include-path + exclude-path (by [Joakim Nohlgård](https://github.com/gebart)) [#747](https://github.com/mull-project/mull/pull/747)
- Fix a possible infinite loop in SourceManager (by [Evan Lojewski](https://github.com/meklort)) [#748](https://github.com/mull-project/mull/pull/748)
- Add [CppUTest](http://cpputest.github.io) support (by [Oskari Mantere](https://github.com/OMantere)) [#750](https://github.com/mull-project/mull/pull/750)
- Fix ppc64le builds (by [Evan Lojewski](https://github.com/meklort)) [#751](https://github.com/mull-project/mull/pull/751)
- Added `-ld-preload` command line option (by [Joakim Nohlgård](https://github.com/gebart)) [#756](https://github.com/mull-project/mull/pull/756)
- Compilation database speedup (by [Joakim Nohlgård](https://github.com/gebart)) [#760](https://github.com/mull-project/mull/pull/760)
- LLVM 10 Support [#761](https://github.com/mull-project/mull/pull/761)
- LLVM 3.9, 4.0, and 5.0 no longer supported [#762](https://github.com/mull-project/mull/pull/762)
- Add command line option to configure timeout per test run [#772](https://github.com/mull-project/mull/pull/772)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2020-03-25..2020-10-14)

## [0.7.0] - 24 Mar 2020

- Introduced online documentation https://mull.readthedocs.io/en/latest/
- Stable and nightly builds are now hosted on [Bintray](http://bintray.com/mull-project) [#676](https://github.com/mull-project/mull/pull/676)
- Ubuntu packages now can be installed/updated via `apt-get` https://mull.readthedocs.io/en/latest/Installation.html#install-on-ubuntu
- Also, packages are now smaller [#690](https://github.com/mull-project/mull/pull/690)
- Mull can read compilation flags from the bitcode file (`-grecord-command-line` compiler option) [#663](https://github.com/mull-project/mull/pull/663)
- Improve JUnit report integration [#660](https://github.com/mull-project/mull/pull/660)
- Added options to control capture of the stderr/stdout from test runs [#674](https://github.com/mull-project/mull/pull/674)
- Fixed a bug with junk detection not reading compilation database correctly [#679](https://github.com/mull-project/mull/pull/679)
- Revamped the logging mechanism [#655](https://github.com/mull-project/mull/pull/655)
- Show warning when there is no debug information [#654](https://github.com/mull-project/mull/pull/654)
- Logger has a debug option [#669](https://github.com/mull-project/mull/pull/669)
- Strict mode added: treat warnings as fatal errors [#673](https://github.com/mull-project/mull/pull/673)
- Work on the "white list" AST search has started [#677](https://github.com/mull-project/mull/pull/677)
- [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-12-15..2020-03-24)

## [0.6.1] - 14 Dec 2019

 - Moved `LogicalAndToOr` and `LogicalOrToAnd` to `experimental` group #638
 - `IDEReporter` now can also show killed mutants next to survived #640
 - Fixed an issue with the compilation database containing relative paths #637
 - Gained first proper integration tests #631
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-12-04..2019-12-14)

## [0.6.0] - 04 Dec 2019

 - Switched to [libirm](https://github.com/mull-project/libirm) - generic library for LLVM mutations #566
 - Started building online documentation: https://mull.readthedocs.io
 - Introduce a more granular mutation operators: https://mull.readthedocs.io/en/latest/SupportedMutations.html
 - Fixed compilation database parsing issue #632 #629
 - Fixed gcc builds #630
 - Report warning when JIT cannot resolve undefined symbol #628
 - Added an option to whitelist mutants by paths (`-include-path=...`) #617
 - Added `-dry-run` options #616
 - Removed the old driver (`mull-driver`) #612
 - Added LLVM 9 support #609
 - Fixed a bug when even junk mutations were applied, resulting in a longer execution time #595
 - Sped up junk detection by an order of magnitude #582
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-08-29..2019-12-04)

## [0.5.0] - 28 Aug 2019

 - Print more info when original test fails #549
 - Reporting JSON to Mutation Testing Elements (initial support) #517, #507
 - Introduce `-exclude-path` option to filter mutations #553
 - Enable reporters configuration via `-reporters` option #555
 - Junk detection for the Scalar Value mutator #557
 - Junk detection for the Replace Assignment mutator #559
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-08-11..2019-08-28)

## [0.4.0] - 11 Aug 2019

 - Fixed the original value use-after-free issue #532, #536
 - Automated release process on macOS #537
 - Fix incorrect handling of the NSW/NUW flags #540
 - Bring back abandoned sandbox approach #541, #542
 - Add LLVM 9 support #544
 - Include build date into the version info #546
 - Include Ubuntu 18.04 into release process #547
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-06-03..2019-08-11)

## [0.3.0] - 02 Jun 2019

 - Add junk detection
   - AndOrReplacement #509
   - MathDiv #511
   - MathMul #511
   - ReplaceCall #512
 - Handle edge case for AND-OR mutator #501
 - Add better handling of edge cases when there is no debug information #519, #520, #524
 - Print more info when Junk Detector fails to parse a file #524
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-05-03..2019-06-02)

## [0.2.0] - 02 May 2019

 - Add FreeBSD Package #503
 - Switch back to PackageMaker on macOS #504
 - Add internal target to validate mutants #500
 - Lots of refactoring
 - [All the changes](https://github.com/mull-project/mull/pulls?q=is%3Apr+merged%3A2019-04-03..2019-05-02)

## [0.1.0] - 02 Apr 2019

 - Initial Release

## [0.0.0] - 16 Apr 2016

 - Initial commit
