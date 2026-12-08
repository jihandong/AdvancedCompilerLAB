#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"

using namespace llvm;

namespace {

struct SkeletonPass : public PassInfoMixin<SkeletonPass> {
    PreservedAnalyses run(Module& M, ModuleAnalysisManager& AM) {
        LLVMContext& context = M.getContext();
        Type* tsT = Type::getInt64Ty(context);
        Type* nameT = PointerType::getUnqual(context);
        Type* voidT = Type::getVoidTy(context);
        bool changed = false;

        for (Function& F : M) {
            if (F.isDeclaration() || F.hasFnAttribute(Attribute::Naked))
                continue;

            SmallVector<ReturnInst*, 4> returns;
            for (BasicBlock& block : F) {
                auto* ret = dyn_cast<ReturnInst>(block.getTerminator());
                // A musttail call must stay immediately before its return.
                if (ret && !block.getTerminatingMustTailCall())
                    returns.push_back(ret);
            }
            if (returns.empty())
                continue;

            FunctionCallee begin = M.getOrInsertFunction("l7_profile_begin", tsT);
            FunctionCallee end = M.getOrInsertFunction("l7_profile_end", voidT, nameT, tsT);

            IRBuilder<> entry(context);
            entry.SetInsertPointPastAllocas(&F);
            Value* start = entry.CreateCall(begin, {}, "profile.start");
            Value* name = entry.CreateGlobalStringPtr(F.getName(), ".profile.name");
            for (ReturnInst* ret : returns)
                IRBuilder<>(ret).CreateCall(end, {name, start});
                // Before return due to insertion before ret instr

            changed = true;
        }

        return changed ? PreservedAnalyses::none() : PreservedAnalyses::all();
    }
};

}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
    return {
        .APIVersion = LLVM_PLUGIN_API_VERSION,
        .PluginName = "Skeleton pass",
        .PluginVersion = "v0.1",
        .RegisterPassBuilderCallbacks = [](PassBuilder& PB) {
            PB.registerPipelineStartEPCallback(
                [](ModulePassManager& MPM, OptimizationLevel Level) {
                    MPM.addPass(SkeletonPass());
                });
        }
    };
}
