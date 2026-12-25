// clang-format off
struct temp {
  int value;
  temp(int v);
  ~temp();
};
struct base { virtual ~base(); };
struct derived : base { ~derived() override; };
void function(const temp &t);
void implicit() { function(temp(1)); }
void indirect(void (*pointer)(const temp &)) { pointer(temp(1)); }
void through_virtual(base *b);
void explicit_call(temp *t) { t->~temp(); }
void explicit_virtual(derived *d) { d->derived::~derived(); }
template <typename T> void explicit_template(T *t) { t->~T(); }
template void explicit_template<temp>(temp *);

// The call to `function` and explicit destructor calls are removed, not the destructors of temporaries.
// The target is fixed because destructors do not return void on arm64 macOS.

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx --target=x86_64-unknown-linux-gnu -O0 -g -grecord-command-line %pass_mull_ir_frontend -S -emit-llvm %S/Output/sandbox/main.cpp -o %S/Output/main.ll
// RUN: grep "^define internal.*cxx_" %S/Output/main.ll | %filecheck %s --dump-input=fail --implicit-check-not=cxx_remove_void_call
// CHECK-DAG:cxx_remove_void_call:{{.*}}main.cpp:10:19:10:36"
// CHECK-DAG:cxx_remove_void_call:{{.*}}main.cpp:13:31:13:41"
// CHECK-DAG:cxx_remove_void_call:{{.*}}main.cpp:14:37:14:59"
// CHECK-DAG:cxx_remove_void_call:{{.*}}main.cpp:15:54:15:61"
