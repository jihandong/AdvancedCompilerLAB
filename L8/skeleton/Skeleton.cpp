#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/MemorySSA.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/Analysis/ScalarEvolutionDivision.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Scalar/LoopPassManager.h"
#include "llvm/Transforms/Utils/ScalarEvolutionExpander.h"

using namespace llvm;

namespace {

struct SkeletonPass : public PassInfoMixin<SkeletonPass> {
    PreservedAnalyses run(Loop& L, LoopAnalysisManager&,
                          LoopStandardAnalysisResults& AR, LPMUpdater&) {
        errs() << "Loop ";
        L.getHeader()->printAsOperand(errs(), false);
        errs() << " in @" << L.getHeader()->getParent()->getName() << '\n';

        // 1. Collect loop invariants.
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
                    changed = true;
                }
            }
        } while (changed);

        // 2. Collect derived I.V.s (I.V. denotes Induction Variables)
        ScalarEvolution& se = AR.SE;
        auto recurrence = [&](Value& value) -> const SCEVAddRecExpr* {
            if (!value.getType()->isIntegerTy())
                return nullptr;
            const auto* rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(&value));
            if (!rec || rec->getLoop() != &L || !rec->isAffine())
                return nullptr;
            return rec;
        };

        // 2a. Basic I.V.s always exist in Phis of header block
        SmallVector<std::pair<PHINode*, const SCEVAddRecExpr*>, 4> bases;
        for (PHINode& phi : L.getHeader()->phis()) {
            if (const auto* rec = recurrence(phi)) {
                bases.emplace_back(&phi, rec);
                errs() << "  Basic IV ";
                phi.printAsOperand(errs(), false);
                errs() << " step=" << *rec->getStepRecurrence(se) << '\n';
            }
        }
        if (bases.empty()) return PreservedAnalyses::all();

        // 2b. find derived inductions vars inside loop body.
        SmallVector<Instruction*, 4> derived;
        for (BasicBlock* block : L.blocks()) {
            for (Instruction& inst : *block) {
                if (isa<PHINode>(inst) || invariants.contains(&inst))
                    continue; // already checked before
                const auto* rec = recurrence(inst);
                if (!rec) continue;

                if (any_of(inst.uses(), [&](const Use& use) {
                        auto* phi = dyn_cast<PHINode>(use.getUser());
                        return phi && phi->getParent() == L.getHeader() &&
                               L.contains(phi->getIncomingBlock(use)) && recurrence(*phi);
                    }))
                    continue; // backedge to Phis to update Basic I.V., should skip it.

                const SCEV* stepj = rec->getStepRecurrence(se);
                const SCEV* startj = rec->getStart();
                for (const auto& [phi, baseRec] : bases) {
                    if (phi->getType() != inst.getType()) continue;

                    // The scale must explain the change on every iteration.
                    //  j = i * scale + offset; step_j = scale * step_i
                    const SCEV* stepi = baseRec->getStepRecurrence(se);
                    const SCEV* starti = baseRec->getStart();
                    const SCEV* remainder;
                    const SCEV* scale;
                    SCEVDivision::divide(se, stepj, stepi, &scale, &remainder);
                    if (remainder->isZero() && se.getMulExpr(scale, stepi) == stepj) {
                        const SCEV* offset =
                            se.getMinusSCEV(startj, se.getMulExpr(scale, starti));
                        errs() << "  Derived I.V. ";
                        inst.printAsOperand(errs(), false);
                        errs() << " base=";
                        phi->printAsOperand(errs(), false);
                        errs() << " scale=" << *scale << " offset=" << *offset << '\n';
                        derived.push_back(&inst);
                        break;
                    }
                }
            }
        }

        // 3. Replace uses first so dead intermediate values need no phi.
        BasicBlock* prehdr = L.getLoopPreheader();
        BasicBlock* latch = L.getLoopLatch();
        if (derived.empty() || !prehdr || !latch) return PreservedAnalyses::all();

        Instruction* prehdrEnd = prehdr->getTerminator();
        SCEVExpander expander(se, L.getHeader()->getModule()->getDataLayout(), "iv");
        bool modified = false;
        for (Instruction* inst : reverse(derived)) {
            if (inst->mayReadOrWriteMemory() || inst->mayHaveSideEffects()) continue;
            if (!inst->use_empty()) { // only handle those who have user-instrs
                const auto* rec = recurrence(*inst);
                if (!rec) continue;
                const SCEV* startj = rec->getStart();
                const SCEV* stepj = rec->getStepRecurrence(se);
                if (!expander.isSafeToExpandAt(startj, prehdrEnd) ||
                    !expander.isSafeToExpandAt(stepj, prehdrEnd))
                    continue;

                // 3b. insert Phis for derived I.V.
                Type* type = inst->getType();
                Value* start = expander.expandCodeFor(startj, type, prehdrEnd);
                Value* step = expander.expandCodeFor(stepj, type, prehdrEnd);
                auto* phi = PHINode::Create(type, 2, "iv", &L.getHeader()->front());
                auto* next = BinaryOperator::CreateAdd(phi, step, "iv.next", latch->getTerminator());
                phi->addIncoming(start, prehdr);
                phi->addIncoming(next, latch);
                inst->replaceAllUsesWith(phi);
            }
            inst->eraseFromParent();
            modified = true;
        }

        if (!modified) return PreservedAnalyses::all();
        se.forgetTopmostLoop(&L);
        auto preserved = getLoopPassPreservedAnalyses();
        preserved.preserve<MemorySSAAnalysis>();
        return preserved;
    }
};

/* STUDY NOTES:
 * 1. common way to do LLVM IR transfromation
 * LLVM value* -> const SCEV*, which means Scalar Evolution, containing analyze results,
 *  of course along with position info.
 * const SCEV* -> LLVM value*, through SCEVExpander.
 *
 * 2. No need to worry about name conflict, BinaryOperator::CreateXXX would solve by
 *  adding a number suffix.
 **/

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
