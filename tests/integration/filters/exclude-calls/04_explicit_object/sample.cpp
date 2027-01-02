// clang-format off
struct Buffer {
  int cap = 0;
  void hint(this Buffer &self, int n) {
    self.cap = n;
  }
};

Buffer &pick(int idx, Buffer &b) {
  return idx > 0 ? b : b;
}

int main() {
  Buffer buffer;
  int a = 1;
  int b = 2;
  pick(a + b, buffer).hint(a + b);
  return 0;
}

// Needs clang 18 for explicit object parameters, 22 is the closest feature
// REQUIRES: llvm_22_or_higher
// RUN: cd %S && %clang_cxx %sysroot -std=c++23 -O0 %pass_mull_ir_frontend -g -grecord-command-line %s -o %s.exe
// RUN: unset TERM; %mull_runner --minimum-timeout 1000 --allow-surviving --ide-reporter-show-killed %s.exe | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines

// CHECK:[info] Survived mutants (1/1):
// CHECK-NEXT:{{.*}}/sample.cpp:17:10: warning: Survived: Replaced + with - [cxx_add_to_sub]
// CHECK-NEXT:  pick(a + b, buffer).hint(a + b);
// CHECK-NEXT:         ^
// CHECK-NEXT:[info] Mutation score: 0%
