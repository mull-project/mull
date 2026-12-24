// clang-format off
struct temp {
  int value;
  temp(int v) : value(v) {}
  ~temp() {}
};
static int sum = 0;
void function(const temp &t) noexcept { sum += t.value; }
extern "C" void c_function(const temp &t) noexcept { sum += t.value; }
void renamed(const temp &t) noexcept __asm__("other_name");
void renamed(const temp &t) noexcept { sum += t.value; }
template <typename T> void function_template(const T &t) noexcept { sum += t.value; }
namespace { void internal(const temp &t) noexcept { sum += t.value; } }
struct base {
  void method(const temp &t) noexcept { sum += t.value; }
  static void static_method(const temp &t) noexcept { sum += t.value; }
  virtual void virtual_method(const temp &) noexcept {}
  void operator<<(const temp &t) noexcept { sum += t.value; }
};
struct derived final : base {
  void virtual_method(const temp &t) noexcept override { sum += t.value; }
};
template <typename T> void in_template(T value) { function(temp(value)); }
int main() {
  derived d;
  void (*pointer)(const temp &) = function;
  auto first = [](const temp &t) noexcept { sum += t.value; };
  auto second = [](const temp &t) noexcept { sum += t.value; };
  function(temp(1));
  c_function(temp(1));
  renamed(temp(1));
  function_template(temp(1));
  internal(temp(1));
  d.method(temp(1));
  base::static_method(temp(1));
  d.virtual_method(temp(1));
  d << temp(1);
  second(temp(1));
  first(temp(1));
  pointer(temp(1));
  in_template(1);
  return sum != 13;
}

// The callee in the IR matches the one in the source, whatever its name is.
// The destructors of the temporaries, called at the same locations, are not mutated.

// RUN: rm -rf %S/Output && mkdir -p %S/Output/sandbox
// RUN: cp %s %S/mull.yml %S/Output/sandbox/
// RUN: cd %S/Output/sandbox && %clang_cxx %sysroot -O0 -g -grecord-command-line %pass_mull_ir_frontend %S/Output/sandbox/main.cpp -o %S/Output/main.exe %libcxx
// RUN: cd %S/Output/sandbox && %mull_runner -allow-surviving -reporters=IDE -ide-reporter-show-killed %S/Output/main.exe | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines
// CHECK:[info] Killed mutants (13/13):
// CHECK-NEXT:{{.*}}main.cpp:23:51: warning: Killed: Replaced function(temp(value)) with (void)(temp(value)) [cxx_remove_void_call]
// CHECK-NEXT:template <typename T> void in_template(T value) { function(temp(value)); }
// CHECK-NEXT:                                                  ^
// CHECK-NEXT:{{.*}}main.cpp:29:3: warning: Killed: Replaced function(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  function(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:30:3: warning: Killed: Replaced c_function(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  c_function(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:31:3: warning: Killed: Replaced renamed(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  renamed(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:32:3: warning: Killed: Replaced function_template(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  function_template(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:33:3: warning: Killed: Replaced internal(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  internal(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:34:3: warning: Killed: Replaced d.method(temp(1)) with ((void)(d), (void)(temp(1))) [cxx_remove_void_call]
// CHECK-NEXT:  d.method(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:35:3: warning: Killed: Replaced base::static_method(temp(1)) with (void)(temp(1)) [cxx_remove_void_call]
// CHECK-NEXT:  base::static_method(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:36:3: warning: Killed: Replaced d.virtual_method(temp(1)) with ((void)(d), (void)(temp(1))) [cxx_remove_void_call]
// CHECK-NEXT:  d.virtual_method(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:37:3: warning: Killed: Replaced d << temp(1) with ((void)(d), (void)(temp(1))) [cxx_remove_void_call]
// CHECK-NEXT:  d << temp(1);
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:38:3: warning: Killed: Replaced second(temp(1)) with ((void)(second), (void)(temp(1))) [cxx_remove_void_call]
// CHECK-NEXT:  second(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:39:3: warning: Killed: Replaced first(temp(1)) with ((void)(first), (void)(temp(1))) [cxx_remove_void_call]
// CHECK-NEXT:  first(temp(1));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}main.cpp:41:3: warning: Killed: Replaced in_template(1) with (void)(1) [cxx_remove_void_call]
// CHECK-NEXT:  in_template(1);
// CHECK-NEXT:  ^
// CHECK-NEXT:[info] Mutation score: 100%
