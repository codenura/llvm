//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements a pass that returns the value stored to a function's
// return slot directly when that store dominates the only return.
//
//===----------------------------------------------------------------------===//

#include "PassDetail.h"
#include "mlir/IR/Dominance.h"
#include "clang/CIR/Dialect/IR/CIRDialect.h"
#include "clang/CIR/Dialect/Passes.h"

using namespace mlir;

namespace mlir {
#define GEN_PASS_DEF_CIRFORWARDRETURNSTORE
#include "clang/CIR/Dialect/Passes.h.inc"
} // namespace mlir

namespace {

struct CIRForwardReturnStorePass
    : public impl::CIRForwardReturnStoreBase<CIRForwardReturnStorePass> {
  using CIRForwardReturnStoreBase::CIRForwardReturnStoreBase;

  void runOnOperation() override;
};

/// Returns `op` as a store to `slot` if it is one that may be forwarded.
static cir::StoreOp getStoreToSlot(Operation *op, Value slot) {
  auto store = dyn_cast_if_present<cir::StoreOp>(op);
  if (!store || store.getAddr() != slot || store.isVolatileOrAtomic())
    return {};
  return store;
}

/// Finds the store whose value `load` (the load of the return slot feeding the
/// function's only return) can be replaced with. This follows
/// findDominatingStoreToReturnValue in clang/lib/CodeGen/CGCall.cpp, except
/// that a single store may dominate the load from any block, not only through
/// a chain of single predecessors.
static cir::StoreOp findDominatingStoreToReturnSlot(cir::LoadOp load,
                                                    DominanceInfo &domInfo) {
  Value slot = load.getAddr();

  // If the slot has other uses than one store and the load, only the operation
  // right before the load is considered.
  if (!slot.hasNUses(2))
    return getStoreToSlot(load->getPrevNode(), slot);

  Operation *user = *llvm::find_if(slot.getUsers(), [&](Operation *user) {
    return user != load.getOperation();
  });
  cir::StoreOp store = getStoreToSlot(user, slot);
  if (!store || !domInfo.properlyDominates(store, load))
    return {};
  return store;
}

/// Classic codegen only stores scalars to the return value slot with a single
/// store; aggregates and complex values are copied or stored by parts.
static bool isScalarSlotType(Type type) {
  return !isa<cir::RecordType, cir::ArrayType, cir::ComplexType>(type);
}

void CIRForwardReturnStorePass::runOnOperation() {
  // Classic codegen returns through a single return block, so only a function
  // with one return of a value is a candidate.
  cir::ReturnOp ret;
  WalkResult walk = getOperation().walk([&](cir::ReturnOp op) {
    if (op.getInput().empty())
      return WalkResult::advance();
    if (ret)
      return WalkResult::interrupt();
    ret = op;
    return WalkResult::advance();
  });
  if (walk.wasInterrupted() || !ret)
    return;

  auto load = ret.getInput().front().getDefiningOp<cir::LoadOp>();
  if (!load || !load->hasOneUse() || load->getBlock() != ret->getBlock() ||
      load.isVolatileOrAtomic())
    return;
  auto slot = load.getAddr().getDefiningOp<cir::AllocaOp>();
  if (!slot || !slot.getReturnSlot() || !isScalarSlotType(slot.getAllocaType()))
    return;

  cir::StoreOp store =
      findDominatingStoreToReturnSlot(load, getAnalysis<DominanceInfo>());
  if (!store)
    return;

  // As in classic codegen, the return takes the store's location.
  ret.getInputMutable().assign(store.getValue());
  ret->setLoc(store.getLoc());
  load.erase();
  store.erase();
  if (slot->use_empty())
    slot.erase();
}

} // namespace

std::unique_ptr<Pass> mlir::createCIRForwardReturnStorePass() {
  return std::make_unique<CIRForwardReturnStorePass>();
}
