static int handle(int kind, int a, int b) {
  switch (kind) {
  case 0:
    return 0;
  case 1:
    if ((a < b) && (b == 10)) {
      return a + b;
    }
    return -1;
  case 2:
    return a + b;
  default:
    return -2;
  }
}

static int never_true(int a, int b) {
  if (a == 100) {
    return a + b;
  }
  return 0;
}

int main(void) {
  int failures = 0;
  failures += handle(0, 0, 0) != 0;
  failures += handle(1, 5, 10) != 15;
  failures += handle(1, 12, 10) != -1;
  failures += handle(1, 5, 9) != -1;
  failures += handle(3, 0, 0) != -2;
  failures += never_true(1, 2) != 0;
  return failures;
}

// clang-format off
// Covered code nested in an unexecuted gap region (switch body), and a
// condition that is never true (zero-count branch region), are covered.
// RUN: %clang_cc %sysroot %s %pass_mull_ir_frontend -g -fprofile-instr-generate -fcoverage-mapping -o %s.exe
// RUN: env LLVM_PROFILE_FILE=%s.profraw %s.exe
// RUN: %llvm_profdata merge %s.profraw -o %s.profdata
// RUN: unset TERM; %mull_runner --allow-surviving -ide-reporter-show-killed -include-not-covered -coverage-info %s.profdata %s.exe 2>&1 | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines
// CHECK:[info] Killed mutants (4/6):
// CHECK:{{^.*}}main.c:6:12: warning: Killed: Replaced < with >= [cxx_lt_to_ge]
// CHECK:{{^.*}}main.c:6:23: warning: Killed: Replaced == with != [cxx_eq_to_ne]
// CHECK:{{^.*}}main.c:7:16: warning: Killed: Replaced + with - [cxx_add_to_sub]
// CHECK:{{^.*}}main.c:18:9: warning: Killed: Replaced == with != [cxx_eq_to_ne]
// CHECK:[info] Not Covered mutants (2/6):
// CHECK:{{^.*}}main.c:11:14: warning: Not Covered: Replaced + with - [cxx_add_to_sub]
// CHECK:{{^.*}}main.c:19:14: warning: Not Covered: Replaced + with - [cxx_add_to_sub]
// CHECK:[info] Mutation score: 66%
