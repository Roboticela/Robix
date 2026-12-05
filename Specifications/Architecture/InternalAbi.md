# Robix internal ABI

Robix LLVM modules carry the integer `Robix Internal ABI` module flag. Version 3 encodes package ABI families and canonical signatures in published native symbols. Version 2 introduced the virtual receiver layout. LLVM rejects modules with conflicting values when they are linked as IR. C and other foreign modules can omit the flag. Rebuild precompiled Robix packages when this version changes.

The ABI for a compiled function is described by its lowered LLVM signature. Integer, Boolean, floating-point, address, and native-width parameters and results use their corresponding LLVM types. Ordinary struct values are passed and returned as LLVM record values, with physical register or stack placement delegated to the target backend. Void results carry no value. C-specific extension attributes on foreign declarations and calls express the platform C ABI.

A borrowed class argument passes the address of the object. Primitive Ref and MutRef arguments also pass addresses, with the verifier enforcing read-only or exclusive access before lowering. A moved Owned cell passes one address and transfers cleanup responsibility to the callee.

A throwing function returns an i1 status. After the visible arguments it receives a non-null pointer to the caller's result slot when it has a result, then a non-null pointer to the caller's error slot. On success the callee stores the result and returns false. On failure it stores the error, runs pending cleanups, and returns true. The caller reads only the slot selected by the status and forwards an uncaught error with the same convention.

The Edition 1 callable supported by the frontend is a record containing a code pointer and one captured Int32. The indirect call passes the stored capture and the visible Int32 argument to that code pointer. A closure snapshots its capture when constructed. The verifier rejects mutable, borrowed, and moved captures in this ABI.

A virtual class family preserves the concrete receiver in a tagged record attached to the class value. A base projection copies the receiver state by value and preserves the object's identity. Dispatch reads the tag to select a method and applies any updates to the visible base fields before invoking it. Explicit `Base.Member` calls the selected base implementation directly. The verifier rejects by-value projection layouts with a storage cycle or destructor-owned state.

An interface view contains a borrowed receiver address followed by one function pointer per interface member, in member name order. Converting to a parent interface copies the address and the subset of slots in the parent signature. Each slot points to a thunk that loads the receiver, invokes the member, and dispatches virtually when the member is virtual.

A generic aggregate or interface has a nominal identity formed from its fully qualified declaration name, argument count, and length-prefixed canonical argument identities. Type aliases share the specialization of their underlying type. Generic functions use one erased symbol for their declaration. Their type-parameter arguments and results are passed by address.

Runtime type metadata for a polymorphic value uses the same family-local integer tag that selects its receiver payload. A tag of zero represents the statically known class. Compiler-generated membership tests use the tag to recognize the concrete class, its ancestors, and the interfaces it implements. Dynamic Let bindings use a separate tag and payload representation.

Destructors accept the concrete object record and return void. An unwind entry accepts a non-null address of the saved record, loads it, and invokes the destructor. Normal scope exit unregisters the unwind entry before calling the destructor. A derived destructor runs its body before the base destructor, with the base cleanup registered while the derived body executes.

The hosted entry wrapper translates the C process arguments into an Arguments record that excludes the executable name. A zero-count launcher provides an empty record. For an ExitCode entry the wrapper initializes exit reporting before calling the application and translates its result back to the platform status. Freestanding code uses the target's startup contract and does not require the hosted wrapper.

A managed package can publish a precompiled implementation as LLVM bitcode and expose its scalar entry points through `Binary Function` declarations with matching qualified names. The consumer supplies the implementation with `--LinkRobix` and authorizes the declaring package with `--TrustPackage`. Package declarations passed this way use the internal Robix ABI, with aggregates, generics, and exception contracts kept on the source side of the boundary.

Before linking a binary package, the backend validates its target triple and data layout. The build driver compares its ABI version and the exact LLVM signatures of the imported functions. The binary path accepts fixed scalar definitions with the Robix calling convention and rejects foreign extension attributes.

Native C imports use Extern and the target's C calling convention. Binary package imports keep Robix's internal signature. A C bitcode module has no internal ABI flag and therefore cannot satisfy a Binary Function declaration.

The managed ABI version is defined in [RobixInternalAbi.h](../../Native/Include/RobixInternalAbi.h). Changes to an existing managed representation or calling sequence require a version increment. A consumer and every supplied binary package must carry the same version. Rebuild the package and consumer together when moving to a new version.
