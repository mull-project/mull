// clang-format off
static int destroyed = 0;
struct cleanup {
  ~cleanup() { destroyed++; }
};
int function(int value) {
  if (value < 0) { throw value; }
  return value;
}
double floating(double value) { return value; }
bool boolean(bool value) { return value; }
int under_cleanup() {
  cleanup c;
  int a = function(1);
  bool b = floating(2.0) == 2.0;
  bool t = boolean(true);
  bool f = boolean(false);
  return a == 1 && b && t && !f;
}
int in_try() {
  try {
    return function(-5);
  } catch (int caught) {
    return caught;
  }
}
int main() {
  bool ok = under_cleanup() == 1;
  int caught = in_try();
  return !(ok && caught == -5 && destroyed == 1);
}

// Calls with a cleanup or a handler are `invoke` instructions

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend %S/Output/sandbox/main.cpp -o %S/Output/main.exe %libcxx
// RUN: cd %S/Output/sandbox && %mull_runner -allow-surviving -reporters=IDE -ide-reporter-show-killed %S/Output/main.exe | %filecheck %s --dump-input=fail
// CHECK:[info] Killed mutants (12/14):
// CHECK-DAG:{{.*}}main.cpp:14:11: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:14:11: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:15:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:15:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:16:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:17:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:22:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:22:12: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:28:13: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:28:13: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:29:16: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:29:16: warning: Killed: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK:[info] Survived mutants (2/14):
// CHECK-DAG:{{.*}}main.cpp:16:12: warning: Survived: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:17:12: warning: Survived: Replaced {{.*}} with {{.*}} [cxx_replace_scalar_call_zr]
// CHECK:[info] Mutation score: 85%
