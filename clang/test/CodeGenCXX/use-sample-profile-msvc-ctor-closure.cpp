// Test that the MSVC constructor closures carry the "use-sample-profile"
// attribute when sample profile is enabled, so that they are inline-compatible
// with the constructors they forward to.

// REQUIRES: x86-registered-target

// RUN: printf 'trigger:100000:100000\n 1: 100000\n' > %t.prof
// RUN: %clang_cc1 -triple i686-pc-windows-msvc -std=c++14 -O2 -disable-llvm-passes \
// RUN:   -fcxx-exceptions -fms-extensions -fprofile-sample-use=%t.prof %s \
// RUN:   -emit-llvm -o - | FileCheck %s

// Default constructor closure (??_F...): an exported default constructor with
// default arguments gets a wrapper that fills in the default arguments.
struct DefaultClosure {
  __declspec(dllexport) DefaultClosure(int n = 42) {}
};

// Copy constructor closure (??_O...): throwing an exception whose type has a
// copy constructor with an extra default parameter requires the copy-ctor
// closure entry point.
struct CopyClosure {
  CopyClosure(const CopyClosure &, int n = 42);
};
void trigger(CopyClosure &c) {
  throw c;
}

// CHECK: define{{.*}}@"??_FDefaultClosure@@QAEXXZ"{{.*}} #[[DEFAULT_ATTR:[0-9]+]]
// CHECK: define{{.*}}@"??_OCopyClosure@@QAEXABU0@@Z"{{.*}} #[[COPY_ATTR:[0-9]+]]
// CHECK: attributes #[[DEFAULT_ATTR]] = {{.*}} "use-sample-profile"
// CHECK: attributes #[[COPY_ATTR]] = {{.*}} "use-sample-profile"
