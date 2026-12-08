define i32 @choose(i32 %x, double %weight, ptr %p, i32 %y) {
entry:
  %negative = icmp slt i32 %x, 0
  br i1 %negative, label %left, label %right
left:
  ret i32 %x
right:
  ret i32 %y
}

define i32 @main() {
  %a = call i32 @choose(i32 -7, double 1.0, ptr null, i32 8)
  %b = call i32 @choose(i32 2, double 2.0, ptr null, i32 7)
  %sum = add i32 %a, %b
  ret i32 %sum
}
