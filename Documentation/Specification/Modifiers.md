# Edition 1 contextual keywords and modifiers

Contextual words lex as identifiers. The parser interprets them as keywords in their grammar positions. For example, `Function Set` declares a function named `Set`, and `Set(storage);` inside an accessor list declares a setter. Case recovery at a keyword position emits `03.01`.

| Word | Position and effect |
| --- | --- |
| `Public`, `Private`, `Internal` | At a managed package declaration or a member. Public is the default. Private members belong to their declaring type. Private and internal package declarations are available within the same package, including its source parts. Internal members are available across that package. |
| `Protected` | At a class member. The declaring class and its subclasses can access the member. |
| `Static` | At a class or struct member. The member has no instance receiver. |
| `Mut` | Before a local `Var`, a supported scalar parameter, or an instance field or automatic property. |
| `Abstract` | Before a class or an unimplemented member of an abstract class. |
| `Virtual`, `Override`, `Sealed` | On compatible instance methods or properties. `Sealed Class` closes inheritance and `Sealed Override` closes the override chain. |
| `Partial` | A staged declaration modifier. A partial declaration receives `Modifier005`. |
| `Property`, `Get`, `Set` | At a member declaration or within an explicit accessor list. |
| `Where` | After a generic type parameter list or generic function result annotation. |
| `Operator` | Before a package `Function` declaration. It registers a named two-operand infix operator under the same contract as `Infix Function`. |
| `Variadic` | Before the final parameter's name. It is equivalent to `...` in a supported variadic signature. |
| `Extern` | Before a bootstrap foreign function declaration, optionally after `Unsafe`. ABI and foreign safety checks still apply. |

Member modifiers appear in this order when present. Start with one visibility modifier, then `Static`, then `Mut` or `Sealed`, and finish with one dispatch modifier. Only combinations allowed by the member kind are accepted. Static members cannot use instance mutation or dispatch modifiers. An override cannot reduce inherited visibility. Explicit getter and setter visibility can narrow the property's access.

`Modifier001` reports duplicates, `Modifier002` reports conflicting or inapplicable modifiers, and `Modifier003` reports order violations. Access violations produce `Modifier004`.
