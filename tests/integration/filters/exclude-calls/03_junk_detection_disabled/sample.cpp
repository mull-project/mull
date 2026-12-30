// clang-format off
static int sink = 0;
void skip_me() {
  sink = 1;
}

int main() {
  skip_me();
  return 0;
}

// RUN: cd %S && %clang_cxx %sysroot -O0 %pass_mull_ir_frontend -g -grecord-command-line %s -o %s.exe | %filecheck %s --dump-input=fail --check-prefix=CHECK-COMPILE
// RUN: unset TERM; %mull_runner --allow-surviving --ide-reporter-show-killed %s.exe | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines

// CHECK-COMPILE:[warning] excludeCalls has no effect when junkDetectionDisabled is enabled.
// CHECK:[info] Survived mutants (1/1):
// CHECK-NEXT:{{.*}}/sample.cpp:8:3: warning: Survived: Replaced with  [cxx_remove_void_call]
// CHECK-NEXT:  skip_me();
// CHECK-NEXT:  ^
// CHECK-NEXT:[info] Mutation score: 0%
