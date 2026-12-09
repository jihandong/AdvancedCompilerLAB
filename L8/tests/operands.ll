; ModuleID = '<stdin>'
source_filename = "tests/operands.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: noinline nounwind uwtable
define dso_local void @operands(i32 noundef %x, i32 noundef %divisor, i32 noundef %limit, ptr noundef %p) #0 {
entry:
  %add = add nsw i32 %x, 3
  br label %for.cond

for.cond:                                         ; preds = %for.inc, %entry
  %phase.0 = phi i32 [ 0, %entry ], [ 1, %for.inc ]
  %i.0 = phi i32 [ 0, %entry ], [ %inc, %for.inc ]
  %cmp = icmp slt i32 %i.0, %limit
  br i1 %cmp, label %for.body, label %for.end

for.body:                                         ; preds = %for.cond
  %mul = mul nsw i32 %add, 4
  %add1 = add nsw i32 %mul, 1
  %div = sdiv i32 %add1, %divisor
  %0 = load volatile i32, ptr %p, align 4
  %add2 = add nsw i32 %0, %div
  %add3 = add nsw i32 %add2, %i.0
  %add4 = add nsw i32 %add3, %phase.0
  store volatile i32 %add4, ptr %p, align 4
  br label %for.inc

for.inc:                                          ; preds = %for.body
  %inc = add nsw i32 %i.0, 1
  br label %for.cond, !llvm.loop !6

for.end:                                          ; preds = %for.cond
  ret void
}

attributes #0 = { noinline nounwind uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2, !3, !4}
!llvm.ident = !{!5}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{i32 7, !"PIE Level", i32 2}
!3 = !{i32 7, !"uwtable", i32 2}
!4 = !{i32 7, !"frame-pointer", i32 2}
!5 = !{!"Ubuntu clang version 17.0.6 (23ubuntu7)"}
!6 = distinct !{!6, !7}
!7 = !{!"llvm.loop.mustprogress"}
