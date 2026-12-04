#ifndef ROBIX_KERNEL_H
#define ROBIX_KERNEL_H

#include <string.h>

/* These names have type, literal, or instruction semantics supplied by the
   compiler. Public APIs, including native-backed APIs, enter lookup through
   ordinary source declarations. There is no fallback to the host library. */
/* Structural words delimit declarations and executable blocks. Contextual
   words such as Mut, Infix, Extern and Syntax are interpreted by the parser. */
#define RX_ACTIVE_RESERVED_WORDS(X) \
    X(Class) X(Struct) X(Enum) X(Interface) X(Function) X(Var) X(Const) \
    X(Constructor) X(Destructor) X(Asm) X(Async) X(Await) \
    X(Return) X(Import) X(If) X(Else) X(While) X(Break) X(Continue) X(Try) X(Catch) X(Throw) X(Throws) X(Panic) X(Diagnostic) X(Report) \
    X(ExitCatalog) X(ExitMessage) X(TerminationHandler) X(Terminate) X(Package) X(Namespace) X(Module) X(Let) \
    X(Extension) X(Validator) X(Attribute) X(True) X(False) X(Null) X(Project) X(Unsafe) \
    X(ForeignContract) X(Permit) X(Section) X(AssemblyContract) X(DmaContract) X(Interrupt) X(Allocator) \
    X(MemoryEffect) X(MemoryBudget) X(GrowthRisk) X(ScopeBudget)

#define RX_STAGED_RESERVED_WORDS(X)
#define RX_RESERVED_WORDS(X) RX_ACTIVE_RESERVED_WORDS(X) RX_STAGED_RESERVED_WORDS(X)
#define RX_ACTIVE_CONTEXTUAL_WORDS(X) \
    X(Property) X(Abstract) X(Sealed) X(Virtual) X(Override) X(Static) X(Private) X(Public) X(Mut) X(Ref) X(Ptr) \
    X(Extern) X(Infix) X(Store) X(Load) X(Syntax) X(As) X(Version) X(Edition) X(Source) X(Type) X(MutRef) X(Is) X(Forward) \
    X(Protected) X(Internal) X(Get) X(Set) X(Where) X(Operator) X(Variadic) X(This) X(Base) X(LanguageProfile)
#define RX_STAGED_CONTEXTUAL_WORDS(X) X(Partial)
#define RX_CONTEXTUAL_WORDS(X) RX_ACTIVE_CONTEXTUAL_WORDS(X) RX_STAGED_CONTEXTUAL_WORDS(X)

#define RX_WORD_STRING(word) #word,
static int rx_reserved_word(const char *name) {
    static const char *const words[] = { RX_RESERVED_WORDS(RX_WORD_STRING) NULL };
    for (int index = 0; words[index]; ++index)
        if (!strcmp(name, words[index])) return 1;
    return 0;
}

static int rx_staged_word(const char *name) {
    static const char *const words[] = { RX_STAGED_RESERVED_WORDS(RX_WORD_STRING) NULL };
    for (int index = 0; words[index]; ++index)
        if (!strcmp(name, words[index])) return 1;
    return 0;
}

static const char *rx_kernel_type(const char *name) {
    static const struct { const char *name; const char *ir; } types[] = {
        {"Int8", "i8"}, {"UInt8", "i8"}, {"Int16", "i16"}, {"UInt16", "i16"},
        {"Int32", "i32"}, {"UInt32", "i32"}, {"Int64", "i64"}, {"UInt64", "i64"},
        {"Float32", "float"}, {"Float64", "double"}, {"Bool", "i1"},
        {"Char", "i32"}, {"String", "ptr"}, {"StringView", "ptr"}, {"Ptr", "ptr"}, {"Void", "void"}, {"Never", "void"}
    };
    if (!strcmp(name, "ISize") || !strcmp(name, "USize"))
        return sizeof(void *) == 8 ? "i64" : "i32";
    for (size_t index = 0; index < sizeof types / sizeof *types; ++index)
        if (!strcmp(name, types[index].name)) return types[index].ir;
    return NULL;
}

/* Keep a reason with each new primitive. Types require representation in
   the verifier and backend. Literal and operation reasons are listed here. */
static const char *rx_primitive_reason(const char *name) {
    static const struct { const char *name; const char *reason; } operations[] = {
        {"Array", "construct a fixed-size scalar array type and value"},
        {"ArgumentCount", "read the number of elements in the current variadic argument pack"},
        {"ArgumentAt", "read one bounds-checked element of a variadic argument pack"},
        {"Int", "alias for Int32"},
        {"UInt", "alias for UInt32"},
        {"IsType", "test the current type tag of a dynamic local"},
        {"AsType", "read a dynamic local after verifying its current type"},
        {"Null", "construct an absent pointer"},
        {"Require", "check a nullable value before extracting its payload"},
        {"OwnWith", "allocate with a registered allocator"},
        {"AllocateWith", "manually allocate with a registered allocator"},
        {"GroupLiveBytes", "measure occupied payload bytes"},
        {"GroupPeakLiveBytes", "measure the maximum occupied payload bytes since construction"},
        {"ObjectStorageBytes", "measure object layout and directly owned payload bytes"},
        {"PointerTo", "associate a native element layout with an opaque pointer inside Unsafe"},
        {"Iterate", "capture an iterable value in a local iterator"},
        {"MapIterate", "map iterator elements as they are requested"},
        {"Generate", "create a local cursor over an iterator function"},
        {"BorrowIterate", "iterate with a local shared collection borrow"},
        {"MutIterate", "iterate with a local exclusive collection borrow"},
        {"IteratorLength", "read a fixed iterator's length"},
        {"IteratorNext", "advance a cursor and report whether it has a current element"},
        {"IteratorCurrent", "read the current element of a cursor"},
        {"IteratorWrite", "write the current element through an exclusive cursor"},
        {"EndIteration", "end an iterator and release its collection borrow"},
        {"PropagateFailure", "return a failed Result from the current callable"},
        {"GroupRetentionMark", "capture current live bytes for a specific collection"},
        {"GroupNetRetainedBytes", "measure the signed change from a collection snapshot"},
        {"GroupReservedBytes", "measure allocation group storage"},
        {"Cache", "allocate a bounded cache with eviction"},
        {"Queue", "allocate a queue with bounded capacity"},
        {"QueueOffer", "enqueue without exceeding the queue capacity"},
        {"QueueTake", "consume the oldest available item"},
        {"Arena", "allocate scope-owned arena storage"},
        {"Region", "allocate region storage"},
        {"Pool", "allocate reusable slots"},
        {"GroupAdd", "obtain an allocation group ticket"},
        {"GroupRead", "read an allocation group slot"},
        {"GroupRemove", "release a pool slot"},
        {"GroupReset", "empty a fixed-capacity memory group"},
        {"OwnedStack", "create a bounded collection of automatic cells"},
        {"PushOwned", "move a cell into an owning stack"},
        {"PopOwned", "recover the last cell from an owning stack"},
        {"Share", "create a reference-counted cell"},
        {"CloneShared", "retain a shared cell"},
        {"Weak", "create a non-owning shared cell handle"},
        {"LockWeak", "promote a live weak handle"},
        {"WeakAlive", "check whether a weak handle can be promoted"},
        {"ReadShared", "read a shared cell"},
        {"DropShared", "release a strong reference"},
        {"SwapEndian", "reverse integer byte order"},
        {"SizeOf", "query target storage size"},
        {"AlignOf", "query target storage alignment"},
        {"OffsetOf", "query target field offset"},
        {"ReadBits", "extract a bit field"},
        {"WriteBits", "replace a bit field"},
        {"PinnedBuffer", "allocate page-locked DMA backing storage"},
        {"Buffer", "reserve a fixed-size initialized buffer"},
        {"BufferRead", "read a bounds-checked buffer element"},
        {"BufferWrite", "write a bounds-checked buffer element"},
        {"BorrowCell", "borrow a live cell without transferring ownership"},
        {"MutBorrowCell", "borrow a live cell exclusively"},
        {"Own", "allocate a cell with scope-owned cleanup"},
        {"Allocate", "allocate a cell with explicit cleanup"},
        {"Release", "release a manual cell through its allocator"},
        {"Move", "transfer an exclusive cell binding"},
        {"CloneCell", "create an independent owner for a copy of a cell's value"},
        {"Adopt", "transfer manual cleanup to a scope"},
        {"Detach", "transfer scope cleanup to the programmer"},
        {"ReadCell", "read from a live cell"},
        {"WriteCell", "write to a live cell"},
        {"MutRef", "exclusively borrow a mutable local"},
        {"WriteRef", "write through an exclusive local borrow"},
        {"Ref", "borrow a local value for the scope of its reference"},
        {"ReadRef", "read the value of a local reference"},
        {"EndBorrow", "end a reference binding before its enclosing scope exits"},
        {"Bind", "capture a value in a callable closure"},
        {"SameObject", "compare class instance identity"},
        {"SameAddress", "compare raw pointer identity"},
        {"SameReference", "compare the addresses of two verified borrows"},
        {"Hash", "compute a hash consistent with built-in value equality"},
        {"Copy", "explicitly copy a copyable struct or array"},
        {"Some", "lift a value into its nullable representation"},
        {"CheckedAdd", "checked integer addition"},
        {"CheckedSubtract", "checked integer subtraction"},
        {"CheckedMultiply", "checked integer multiplication"},
        {"WrappingAdd", "modular integer addition"},
        {"WrappingSubtract", "modular integer subtraction"},
        {"WrappingMultiply", "modular integer multiplication"},
        {"SaturatingAdd", "clamped integer addition"},
        {"SaturatingSubtract", "clamped integer subtraction"},
        {"SaturatingMultiply", "clamped integer multiplication"},
        {"True", "construct a Boolean literal"},
        {"False", "construct a Boolean literal"},
        {"Unsafe", "mark the boundary for raw memory operations"},
        {"ForeignContract", "declare synchronization requirements for a native function"},
        {"Load", "read through a raw pointer inside Unsafe"},
        {"Store", "write through a raw pointer inside Unsafe"},
        {"+", "primitive integer addition"},
        {"-", "primitive integer subtraction"},
        {"*", "primitive integer multiplication"},
        {"&", "primitive conjunction"},
        {"|", "primitive disjunction"},
        {"^", "primitive exclusive disjunction"}
    };
    if (rx_kernel_type(name)) return "define a verified native representation";
    for (size_t index = 0; index < sizeof operations / sizeof *operations; ++index)
        if (!strcmp(name, operations[index].name)) return operations[index].reason;
    return NULL;
}

static int rx_kernel_primitive(const char *name) {
    return rx_primitive_reason(name) != NULL;
}

#endif
