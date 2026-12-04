# Edition 1 numerical operations

Integer `+`, `-`, and `*` use checked arithmetic by default. A statically out-of-range result is a compile error. For evaluated runtime operands, overflow and underflow terminate through the checked failure path. `WrappingAdd`, `WrappingSubtract`, and `WrappingMultiply` retain the low bits. The corresponding `Saturating` operations clamp to the nearest representable bound. The `Checked` forms select the default policy explicitly. The same policies apply during constant evaluation.

Signed division truncates toward zero. The signed remainder has the sign of the numerator or is zero. Dividing the signed minimum by `-1` overflows, and the corresponding remainder is zero. Both operations require a nonzero divisor. A constant invalid divisor or overflowing division produces `Numeric004`.

Bitwise `&`, `^`, `|`, and `~` operate on fixed-width bit patterns. Right shift fills with the sign bit for signed integers and with zero for unsigned integers. Left shift retains the low bits. A count must be between zero and one less than the operand width. Constant violations produce `Numeric005`, and dynamic counts receive a runtime bound check.

Floating arithmetic operates at the declared IEEE precision. Backend floating operations use the ordinary nearest-even environment and retain signed-zero, infinity, and NaN behavior. Ordered comparisons with NaN are false. NaN is unequal to any value, including itself. Positive and negative zero compare equal. The compiler emits regular floating operations without flags that permit reassociation or disregard for exceptional values.

Binary numeric operators require matching resolved operand types. A declaration, argument, return, or numeric constructor can supply a literal's type. Existing values retain their types. Explicit `As` converts between integer types after a range check and between `Float32` and `Float64` using the destination precision. The conversion grammar keeps integer and floating families separate.
