.. code-block:: text

   Mull: Practical mutation testing and fault injection for C and C++

   Usage: mull-runner [OPTIONS] <EXECUTABLE> [RUNNER_ARGS]...

   Arguments:
     <EXECUTABLE>
             Path to the executable under test

     [RUNNER_ARGS]...
             Arguments passed to the test runner

   Options:
         --test-program <PATH>
             Path to a test program (if different from input executable)

         --test-id <ID>
             Identifier of the test program recorded in execution results. Defaults to the canonical path to the test program

         --workers <N>
             Number of parallel workers for mutation search

         --timeout <MS>
             Timeout per test run in milliseconds

         --include-not-covered
             Include mutants on lines not covered by tests

         --dry-run
             Skip mutant execution, only discover and report mutants

         --ld-search-path <DIR>
             Library search path

         --coverage-info <PATH>
             Path to the coverage info file (LLVM profdata)

         --debug-coverage
             Print coverage ranges

         --minimum-timeout <MS>
             Minimum timeout per mutant run in milliseconds. The actual timeout is max(baseline*10, minimum-timeout)

         --no-cache
             Do not reuse or record mutant results

         --cache-path <PATH>
             Mutant results cache, can be shared between test programs. When a program changes, its killed mutants stay killed and the others run again. Defaults to a file in the temp directory per executable, test program, arguments, dynamic libraries and their contents

         --reporters <REPORTER>
             Output reporters to use, more than one can be used at the same time

             Possible values:
             - IDE:               IDE-friendly output with file:line:column format
             - SQLite:            SQLite database for offline analysis
             - GitHubAnnotations: GitHub Actions annotation format
             - Patches:           Generate patch files for each mutation
             - Elements:          Mutation Testing Elements JSON/HTML report
             - Sarif:             SARIF 2.1.0 report (Static Analysis Results Interchange Format)

         --report-dir <DIR>
             Directory for report output files

             [default: .]

         --report-name <NAME>
             Filename for the report (only for supported reporters)

         --report-patch-base <DIR>
             Base directory for patch file paths

             [default: .]

         --ide-reporter-show-killed
             Show killed mutations in IDE reporter output

         --ide-reporter-show-patches
             Show a patch for each mutation in IDE reporter output, paths relative to --report-patch-base

         --debug
             Enable debug mode with additional diagnostic output

         --strict
             Treat warnings as fatal errors

         --allow-surviving
             Do not treat surviving mutants as an error

         --mutation-score-threshold <SCORE>
             Minimum mutation score (0-100) required for success

             [default: 100]

         --no-test-output
             Does not capture output from test runs

         --no-mutant-output
             Does not capture output from mutant runs

         --no-output
             Combines --no-test-output and --no-mutant-output

         --sqlite-busy-timeout <MS>
             SQLite reporter busy timeout in milliseconds. When the database is locked by another writer, mull will retry for this long before giving up with "database is locked"

             [default: 5000]

     -h, --help
             Print help (see a summary with '-h')

     -V, --version
             Print version
