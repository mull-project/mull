// clang-format off
static int sum = 0;
struct cleanup {
  ~cleanup() { sum += 1; }
};
void function(int value) {
  if (value < 0) { throw value; }
  sum += value;
}
void under_cleanup() {
  cleanup c;
  function(10);
}
int in_try(int value) {
  try {
    function(value);
  } catch (int caught) {
    return caught;
  }
  return 0;
}
int main() {
  under_cleanup();
  int caught = in_try(-5);
  return !(sum == 11 && caught == -5);
}

// Calls with a cleanup or a handler are `invoke` instructions, the implicit destructor call is not mutated.

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend %S/Output/sandbox/main.cpp -o %S/Output/main.exe %libcxx
// RUN: cd %S/Output/sandbox && %mull_runner -allow-surviving -reporters=IDE -ide-reporter-show-killed %S/Output/main.exe | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines
// CHECK:[info] Killed mutants (3/3):
// CHECK-NEXT:{{.*}}main.cpp:12:3: warning: Killed: Replaced function(10) with (void)(10) [cxx_remove_void_call]
// CHECK-NEXT:  function(10);
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:16:5: warning: Killed: Replaced function(value) with (void)(value) [cxx_remove_void_call]
// CHECK-NEXT:    function(value);
// CHECK-NEXT:    ^
// CHECK-NEXT:{{.*}}main.cpp:23:3: warning: Killed: Replaced under_cleanup() with  [cxx_remove_void_call]
// CHECK-NEXT:  under_cleanup();
// CHECK-NEXT:  ^
// CHECK-NEXT:[info] Mutation score: 100%
