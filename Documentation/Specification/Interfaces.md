# Edition 1 interfaces and inheritance

An `Interface` declares public method signatures and read-only property signatures. It can take generic type parameters. A colon lists previously declared parent interfaces. A derived interface includes its parents' members. Inherited requirements with identical signatures merge. Incompatible requirements produce `Interface001`, and self-inheritance is rejected. Interface bodies contain signatures.

A concrete class or struct explicitly lists the interfaces it implements. Its public instance members must match the required parameter types, result types, and member kind. A class can implement several interfaces and inherit from at most one class. Selecting a parent interface from a derived interface preserves the original receiver and its dispatch targets. Calls through interface views dispatch to the concrete implementation.

`Abstract` members require implementation in a concrete subclass. `Virtual` allows a member to be replaced with `Override`. An override requires the same member kind, parameter types, and result type as the inherited declaration. `Sealed Override` prevents further overrides. An inherited member cannot be silently hidden or given more restrictive visibility. A sealed class cannot be used as a base and an abstract class cannot be instantiated.

`This.member` selects a member of the current receiver. `Base.member` explicitly selects a base implementation. Calls on a statically known class resolve with that class's member table. For dynamic dispatch across concrete types, use an interface view. Base projection preserves object identity and is restricted for destructible owners to prevent slicing. Struct values remain copyable aggregates and do not participate in class inheritance.
