#include <string>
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
            FunctionType* endType = FunctionType::get(voidT, {nameT, tsT, nameT}, true);
            FunctionCallee end = M.getOrInsertFunction("l7_profile_end", endType);

            IRBuilder<> entry(context);
            entry.SetInsertPointPastAllocas(&F);
            Value* start = entry.CreateCall(begin, {}, "profile.start");
            Value* name = entry.CreateGlobalStringPtr(F.getName(), ".profile.name");
            SmallVector<Value*, 8> endArgs = {name, start, nullptr};
            std::string format;
            for (Argument& arg : F.args()) {
                if (!format.empty())
                    format += ", ";
                StringRef label = arg.getName();
                format += !label.empty() && !label.contains('%') && !label.contains('\0')
                    ? label.str() : "arg" + std::to_string(arg.getArgNo());
                format += '=';

                if (arg.getType()->isIntegerTy(32)) {
                    format += "%d";
                    endArgs.push_back(&arg);
                } else { // TODO: can add more type support
                    format += '_';
                }
            }
            endArgs[2] = entry.CreateGlobalStringPtr(format, ".profile.fmt");

            for (ReturnInst* ret : returns)
                IRBuilder<>(ret).CreateCall(end, endArgs);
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
