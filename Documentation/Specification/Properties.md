# Edition 1 properties and member access

`Property Name: Type { Return expression; }` and `Property Name: Type { Get { Return expression; } }` declare computed getters. `Property Name: Type;` is an automatic read-only property. A constructor initializes automatic property storage with its other fields. `Mut Property Name: Type;` adds writable storage. `Static Property` declares a read-only getter without a receiver.

An explicit instance setter uses `Set(field);` after the getter. Its storage must be a mutable field of the same type declared in the class. Both accessors can use `Private` or `Public` within the visibility granted by the property declaration. Write-only properties and setters on virtual or static properties are rejected.

To assign a property, use a mutable local receiver. A simple assignment evaluates the value then calls the setter contract to store it. A compound assignment reads the getter once before evaluating its right operand and writes the result once. Normal borrow and visibility rules apply. Overrides preserve the inherited getter type. Interfaces can require public getters.

`value[index]` uses checked array access or calls an accessible instance `At(index: Int32)` method. The receiver evaluates before the index expression. Getter results follow ordinary copyable result rules. Borrowed references and destructible owners are excluded from property result types. Malformed accessor declarations emit `Property001`.
