// Test that the Itanium thread-local wrapper function carries the
// "use-sample-profile" attribute when sample profile is enabled, so that it is
// inline-compatible with the function that reads the thread_local variable.

// REQUIRES: x86-registered-target

// RUN: printf 'ReadNode:100000:100000\n 1: 100000\n' > %t.prof
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++14 -O2 -disable-llvm-passes \
// RUN:   -fprofile-sample-use=%t.prof %s -emit-llvm -o - | FileCheck %s

extern thread_local int tls;

extern "C" int ReadNode() {
  return tls;
}

// The caller gets "use-sample-profile" from CodeGenFunction::StartFunction,
// and the thread-local wrapper must carry the same attribute, otherwise
// inlining into ReadNode fails with "conflicting attributes".
// CHECK: define{{.*}} @ReadNode{{.*}} #[[READNODE_ATTR:[0-9]+]]
// CHECK: define{{.*}} @_ZTW3tls{{.*}} #[[WRAPPER_ATTR:[0-9]+]]
// CHECK: attributes #[[READNODE_ATTR]] = {{.*}} "use-sample-profile"
// CHECK: attributes #[[WRAPPER_ATTR]] = {{.*}} "use-sample-profile"
