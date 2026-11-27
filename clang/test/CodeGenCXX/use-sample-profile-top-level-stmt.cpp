// Test that the incremental-extensions top-level statement function carries
// the "use-sample-profile" attribute when sample profile is enabled, so that
// any functions called from it are inline-compatible.

// REQUIRES: x86-registered-target

// RUN: printf 'helper:100000:100000\n 1: 100000\n' > %t.prof
// RUN: %clang_cc1 -std=c++20 -fincremental-extensions -triple x86_64-linux-gnu \
// RUN:   -O2 -disable-llvm-passes -fprofile-sample-use=%t.prof %s \
// RUN:   -emit-llvm -o - | FileCheck %s

static int helper() { return 42; }
int n;
n = helper();

// CHECK: define internal void @__stmts__0{{.*}} #[[STMT_ATTR:[0-9]+]]
// CHECK: attributes #[[STMT_ATTR]] = {{.*}} "use-sample-profile"
