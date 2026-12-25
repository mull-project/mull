// clang-format off
struct wrapper {
  int value;
  operator int() const { return value; }
};
static int calls = 0;
wrapper make() { calls++; return wrapper{ 5 }; }
extern "C" int c_function(int x) { return x; }
int renamed(int x) __asm__("other_name");
int renamed(int x) { return x; }
template <typename T> T function_template(T x) { return x; }
int main() {
  auto lambda = [](int x) { return x; };
  int converted = make();
  int a = c_function(1);
  int b = renamed(2);
  int c = function_template(3);
  int d = lambda(4);
  return !(converted == 5 && a == 1 && b == 2 && c == 3 && d == 4 && calls == 1);
}

// `make` returns the wrapper as an integer at the location of the conversion, only the latter is mutated

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend %S/Output/sandbox/main.cpp -o %S/Output/main.exe
// RUN: cd %S/Output/sandbox && %mull_runner -allow-surviving -reporters=IDE -ide-reporter-show-killed %S/Output/main.exe | %filecheck %s --dump-input=fail
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend -S -emit-llvm %S/Output/sandbox/main.cpp -o %S/Output/main.ll
// RUN: grep "^define internal.*cxx_" %S/Output/main.ll | %filecheck %s --dump-input=fail --check-prefix=IR --implicit-check-not=cxx_replace_scalar_call
// CHECK:[info] Killed mutants (10/10):
// CHECK-DAG:{{.*}}main.cpp:14:19: warning: Killed: Replaced {{.*}} with {{.*}}42{{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:14:19: warning: Killed: Replaced {{.*}} with {{.*}}0{{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:15:11: warning: Killed: Replaced {{.*}} with {{.*}}42{{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:15:11: warning: Killed: Replaced {{.*}} with {{.*}}0{{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:16:11: warning: Killed: Replaced {{.*}} with {{.*}}42{{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:16:11: warning: Killed: Replaced {{.*}} with {{.*}}0{{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:17:11: warning: Killed: Replaced {{.*}} with {{.*}}42{{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:17:11: warning: Killed: Replaced {{.*}} with {{.*}}0{{.*}} [cxx_replace_scalar_call_zr]
// CHECK-DAG:{{.*}}main.cpp:18:11: warning: Killed: Replaced {{.*}} with {{.*}}42{{.*}} [cxx_replace_scalar_call_nz]
// CHECK-DAG:{{.*}}main.cpp:18:11: warning: Killed: Replaced {{.*}} with {{.*}}0{{.*}} [cxx_replace_scalar_call_zr]
// CHECK:[info] Mutation score: 100%
// IR-DAG:cxx_replace_scalar_call_nz:{{.*}}main.cpp:14:19:14:25"
// IR-DAG:cxx_replace_scalar_call_zr:{{.*}}main.cpp:14:19:14:25"
// IR-DAG:cxx_replace_scalar_call_nz:{{.*}}main.cpp:15:11:15:24"
// IR-DAG:cxx_replace_scalar_call_zr:{{.*}}main.cpp:15:11:15:24"
// IR-DAG:cxx_replace_scalar_call_nz:{{.*}}main.cpp:16:11:16:21"
// IR-DAG:cxx_replace_scalar_call_zr:{{.*}}main.cpp:16:11:16:21"
// IR-DAG:cxx_replace_scalar_call_nz:{{.*}}main.cpp:17:11:17:31"
// IR-DAG:cxx_replace_scalar_call_zr:{{.*}}main.cpp:17:11:17:31"
// IR-DAG:cxx_replace_scalar_call_nz:{{.*}}main.cpp:18:11:18:20"
// IR-DAG:cxx_replace_scalar_call_zr:{{.*}}main.cpp:18:11:18:20"
