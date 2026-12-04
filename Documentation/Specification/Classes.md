# Edition 1 class declarations

`Class Name { ... }` defines a nominal type. A package or namespace qualifies its name. Managed classes are public by default and can use an explicit `Public` or `Private` modifier. The body lists fields before callable members and can include constants, properties, constructors, and destructors. Class attributes use bracketed names in declaration position.

`Var field: Type;` declares an immutable instance field. `Mut Var field: Type;` permits assignment through a mutable local receiver. A field's access modifier applies to reads and writes. With a copied aggregate, a field assignment updates the receiver's own storage. Resource fields retain their explicit private ownership contracts and cannot be declared with `Mut`.

`Const LIMIT = 42;` and `Static Var limit: Int32 = 42;` define immutable, class-scoped scalar values. A class-qualified reference reads these values, and later constants and methods may use the unqualified name. Instance methods accept a receiver and optional typed parameters. Static methods omit the receiver. A computed `Property` uses a getter body. A `Static Property` supplies a getter without an instance receiver. Class bodies exclude nested types and partial declarations.

Construct a value by calling its type name. A declared `Constructor` initializes the complete field layout. A `Destructor()` handles cleanup for a tracked resource owner. Generic class parameters specialize the class's nominal identity and its fields. A colon introduces one optional base class and additional implemented interfaces. `Abstract Class` permits abstract members, and `Sealed Class` prevents deriving from that class. Members are public by default. Explicit `Private` restricts access to their declaring class.
