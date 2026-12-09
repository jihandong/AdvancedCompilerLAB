#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Scalar/LoopPassManager.h"

using namespace llvm;

namespace {

struct SkeletonPass : public PassInfoMixin<SkeletonPass> {
    PreservedAnalyses run(Loop& L, LoopAnalysisManager&,
                          LoopStandardAnalysisResults&, LPMUpdater&) {
        errs() << "Loop ";
        L.getHeader()->printAsOperand(errs(), false);
        errs() << " in @" << L.getHeader()->getParent()->getName() << '\n';

        SmallPtrSet<const Value*, 16> invariants;
        bool changed;
        do {
            changed = false;
            for (const BasicBlock* block : L.blocks()) {
                for (const Instruction& inst : *block) {
                    if (invariants.contains(&inst) || inst.getType()->isVoidTy() ||
                        inst.mayReadOrWriteMemory() || inst.isEHPad()/*Exception*/ ||
                        isa<PHINode, CallBase, AllocaInst, FreezeInst>(inst))
                        continue; // Check instrs

                    if (!all_of(inst.operands(), [&](const Use& operand) {
                            const Value* value = operand.get();
                            return !isa<UndefValue>(value) &&
                                   (L.isLoopInvariant(value) ||
                                    invariants.contains(value));
                        }))
                        continue; // Check inputs of intrs

                    invariants.insert(&inst);
                    errs() << inst << '\n'; // TODO: collect for later use
                    changed = true;
                }
            }
        } while (changed);

        return PreservedAnalyses::all();
    }
};

}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
    return {
        .APIVersion = LLVM_PLUGIN_API_VERSION,
        .PluginName = "Loop skeleton pass",
        .PluginVersion = "v0.1",
        .RegisterPassBuilderCallbacks = [](PassBuilder& PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, LoopPassManager& LPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                    if (Name != "loop-skeleton")
                        return false;
                    LPM.addPass(SkeletonPass());
                    return true;
                });
        }
    };
}
