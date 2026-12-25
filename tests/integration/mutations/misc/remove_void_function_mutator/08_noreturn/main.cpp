// clang-format off
struct cleanup {
  ~cleanup() {}
};
[[noreturn]] void fail(int value) { throw value; }
[[noreturn]] int fail_int(int value) { throw value; }
void check(int value) {
  if (value < 0) { fail(value); }
}
void check_under_cleanup(int value) {
  cleanup c;
  if (value < 0) { fail(value); }
}
int get(int value) {
  return value < 0 ? fail_int(value) : value;
}
void caller() { check(1); }

// The code after a noreturn call is unreachable, only the call to `check` is mutated.

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend -S -emit-llvm %S/Output/sandbox/main.cpp -o %S/Output/main.ll
// RUN: grep "^define internal.*cxx_" %S/Output/main.ll | %filecheck %s --dump-input=fail --implicit-check-not=cxx_re
// CHECK:cxx_remove_void_call:{{.*}}main.cpp:17:17:17:25"
