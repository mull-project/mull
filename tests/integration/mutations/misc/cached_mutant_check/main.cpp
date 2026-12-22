extern "C" int printf(const char *, ...);

int sum(int a, int b) {
  return a + b;
}

int beforeMain = sum(2, 2);

int main() {
  printf("first call: %d, second call: %d\n", beforeMain, sum(2, 2));
  return 0;
}

// clang-format off

// RUN: %clang_cxx %sysroot %pass_mull_ir_frontend -g %s -o %s.exe
// RUN: %s.exe | %filecheck %s --dump-input=fail --match-full-lines --check-prefix=ORIGINAL
// RUN: env "cxx_add_to_sub:$(realpath %s):4:12:4:13"=1 %s.exe | %filecheck %s --dump-input=fail --match-full-lines --check-prefix=MUTANT

// ORIGINAL:first call: 4, second call: 4
// MUTANT:first call: 0, second call: 0
