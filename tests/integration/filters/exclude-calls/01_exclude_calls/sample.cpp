// clang-format off
namespace fake_std {
inline namespace v1 {
template <typename T>
struct basic_string {
  int cap = 0;
  int len = 0;
  void reserve(int n) {
    cap = n;
  }
  int size() const {
    return len;
  }
};
} // namespace v1

template <typename T>
struct vector {
  int cap = 0;
  int len = 0;
  void reserve(int n) {
    cap = n;
  }
  void push_back(int v) {
    len = v;
  }
  int size() const {
    return len;
  }
};
} // namespace fake_std

namespace my_log {
static int traced = 0;
void trace(int v) {
  traced = v;
}
struct Pair {
  int x;
  int y;
};
void log_pair(Pair p) {
  traced = p.x;
}
template <typename Fn>
void run_lazy(Fn fn) {
  traced = fn();
}
struct Stream {
  Stream &operator<<(int v) {
    traced = v;
    return *this;
  }
};
namespace {
void detail_log(int v) {
  traced = v;
}
} // namespace
} // namespace my_log

struct Logger {
  virtual void trace(int) {}
};

struct NullLogger : Logger {
  int last = 0;
  void trace(int v) override {
    last = v;
  }
};

static int kept_calls = 0;
void keep_void(int v) {
  kept_calls = v;
}

int hint_size(int n) {
  return n;
}

fake_std::vector<int> &pick_vec(int idx, fake_std::vector<int> &v) {
  return idx > 0 ? v : v;
}

my_log::Stream &pick_stream(int idx, my_log::Stream &s) {
  return idx > 0 ? s : s;
}

#define LOG_TRACE(x) my_log::trace(x)

template <typename T>
void reserve_in_template(fake_std::vector<T> &out, int n) {
  out.reserve(n + 1);
}

void exercise(const fake_std::vector<int> &input, Logger &logger, my_log::Stream &stream, int a, int b) {
  fake_std::vector<int> out;
  out.reserve(input.size() + 1);
  reserve_in_template(out, a);
  fake_std::basic_string<char> text;
  text.reserve(input.size());
  my_log::trace(a + b);
  LOG_TRACE(a + b);
  my_log::detail_log(a + b);
  my_log::log_pair({ a + b, a + b });
  my_log::run_lazy([&]() {
    int tmp = a + b;
    return tmp;
  });
  logger.trace(a + b);
  pick_vec(a + b, out).reserve(a + b);
  pick_stream(a + b, stream) << (a + b) << (a + b);
  out.push_back(a + b);
  keep_void(hint_size(a + b));
  int h = hint_size(a + b) + 1;
  (void)h;
}

int main() {
  fake_std::vector<int> in;
  NullLogger logger;
  my_log::Stream stream;
  exercise(in, logger, stream, 2, 3);
  return 0;
}

// RUN: cd %S && %clang_cxx %sysroot -std=c++17 -fno-rtti -fno-exceptions -O0 %pass_mull_ir_frontend -g -grecord-command-line %s -o %s.exe
// RUN: unset TERM; %mull_runner --allow-surviving --ide-reporter-show-killed %s.exe | %filecheck %s --dump-input=fail --strict-whitespace --match-full-lines

// CHECK:[info] Survived mutants (10/10):
// CHECK-NEXT:{{.*}}/sample.cpp:47:12: warning: Survived: Replaced fn() with ((void)(fn), 42) [cxx_replace_scalar_call_nz]
// CHECK-NEXT:  traced = fn();
// CHECK-NEXT:           ^
// CHECK-NEXT:{{.*}}/sample.cpp:47:12: warning: Survived: Replaced fn() with ((void)(fn), 0) [cxx_replace_scalar_call_zr]
// CHECK-NEXT:  traced = fn();
// CHECK-NEXT:           ^
// CHECK-NEXT:{{.*}}/sample.cpp:100:3: warning: Survived: Replaced reserve_in_template(out, a) with ((void)(out), (void)(a)) [cxx_remove_void_call]
// CHECK-NEXT:  reserve_in_template(out, a);
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}/sample.cpp:112:14: warning: Survived: Replaced + with - [cxx_add_to_sub]
// CHECK-NEXT:  pick_vec(a + b, out).reserve(a + b);
// CHECK-NEXT:             ^
// CHECK-NEXT:{{.*}}/sample.cpp:113:17: warning: Survived: Replaced + with - [cxx_add_to_sub]
// CHECK-NEXT:  pick_stream(a + b, stream) << (a + b) << (a + b);
// CHECK-NEXT:                ^
// CHECK-NEXT:{{.*}}/sample.cpp:114:3: warning: Survived: Replaced out.push_back(a + b) with ((void)(out), (void)(a + b)) [cxx_remove_void_call]
// CHECK-NEXT:  out.push_back(a + b);
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}/sample.cpp:114:19: warning: Survived: Replaced + with - [cxx_add_to_sub]
// CHECK-NEXT:  out.push_back(a + b);
// CHECK-NEXT:                  ^
// CHECK-NEXT:{{.*}}/sample.cpp:115:3: warning: Survived: Replaced keep_void(hint_size(a + b)) with (void)(hint_size(a + b)) [cxx_remove_void_call]
// CHECK-NEXT:  keep_void(hint_size(a + b));
// CHECK-NEXT:  ^
// CHECK-NEXT:{{.*}}/sample.cpp:116:28: warning: Survived: Replaced + with - [cxx_add_to_sub]
// CHECK-NEXT:  int h = hint_size(a + b) + 1;
// CHECK-NEXT:                           ^
// CHECK-NEXT:{{.*}}/sample.cpp:124:3: warning: Survived: Replaced exercise(in, logger, stream, 2, 3) with ((void)(in), (void)(logger), (void)(stream), (void)(2), (void)(3)) [cxx_remove_void_call]
// CHECK-NEXT:  exercise(in, logger, stream, 2, 3);
// CHECK-NEXT:  ^
// CHECK-NEXT:[info] Mutation score: 0%
