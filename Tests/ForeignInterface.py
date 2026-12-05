"""Verify a real C-compatible bridge, pointer contracts, and scoped callbacks."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    windows = os.name == "nt"
    suffix = ".exe" if windows else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Foreign.rx"
    provider = work / "Bridge.cpp"
    obj = work / "Bridge.o"
    library = work / ("Bridge.lib" if windows else "libBridge.a")
    executable = work / ("Foreign" + suffix)

    def command(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    provider.write_text("""#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

using Callback = int (*)(int);
struct Pair { int first, second; };
class Handle {
    int value = 9;
public:
    int read() const noexcept { return value; }
};
static Handle handle;
static Callback saved;

extern "C" void* ffi_open(bool open) noexcept { return open ? &handle : nullptr; }
extern "C" int ffi_read(void* input, const int* items, unsigned count, Pair pair,
                        const unsigned char* text, const uint16_t* wide) noexcept {
    if (count != 2 || text[0] != 0xC3 || text[1] != 0xA9 || text[2] ||
        wide[0] != 0xD83D || wide[1] != 0xDE00 || wide[2])
        return -2;
    return static_cast<Handle*>(input)->read() + items[0] + items[1] + pair.first + pair.second;
}

extern "C" int ffi_invoke(Callback callback, int input) noexcept {
    saved = callback;
    return callback(input);
}
extern "C" int ffi_late(int input) noexcept { return saved(input); }
struct Work { Callback callback; int input; int result; };
#ifdef _WIN32
static DWORD WINAPI worker(void* data) {
#else
static void* worker(void* data) {
#endif
    auto* work = static_cast<Work*>(data);
    work->result = work->callback(work->input);
    return 0;
}
extern "C" int ffi_worker(Callback callback, int input) noexcept {
    Work work{callback, input, -3};
#ifdef _WIN32
    HANDLE thread = CreateThread(nullptr, 0, worker, &work, 0, nullptr);
    if (!thread) return -3;
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
#else
    pthread_t thread;
    if (pthread_create(&thread, nullptr, worker, &work)) return -3;
    pthread_join(thread, nullptr);
#endif
    return work.result;
}
""", encoding="ascii")
    command("clang++", "-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti", "-c", provider, "-o", obj)
    command("llvm-ar", "rcs", library, obj)
    program = f'''Import Robix.Interop;
Struct Pair {{ Var first: Int32; Var second: Int32; }}
@NativeLibrary("{library.name}") @ExternalName("ffi_open")
Unsafe Extern Function Open(open: Bool): Robix.Interop.CAbi.COpaqueHandle;
@ExternalName("ffi_read")
Unsafe Extern Function Read(handle: Ptr, items: Ptr, count: UInt32, pair: Pair, utf8: Ptr, utf16: Ptr): Int32;
ForeignContract Read = Borrows;
@ExternalName("ffi_invoke")
Unsafe Extern Function Invoke(callback: Ptr, input: Int32): Int32;
ForeignContract Invoke = SynchronousCallback;
@ExternalName("ffi_late")
Unsafe Extern Function Late(input: Int32): Int32;
@ExternalName("ffi_worker")
Unsafe Extern Function Worker(callback: Ptr, input: Int32): Int32;
ForeignContract Worker = SynchronousCallback;
Function Callback(input: Int32): Int32 => input + 2;
Function Main(): Int32 {{
    Var buffer = Buffer(2);
    BufferWrite(buffer, 0, 2);
    BufferWrite(buffer, 1, 3);
    Unsafe {{
        If (Open(False) != Null) {{ Return 1; }}
        Var handle = Require(Open(True));
        Var value = Read(handle, BufferAddress(buffer), UInt32(2), Pair(3, 4),
            Utf8CString(String("é")), Utf16CString(String("😀")));
        If (!Robix.Interop.Foreign.StatusSucceeded(value - 21)) {{ Return 2; }}
        If (Worker(FunctionAddress(Callback), 40) != Robix.Interop.Foreign.CallbackRejected()) {{ Return 3; }}
        If (Invoke(FunctionAddress(Callback), 40) != 42) {{ Return 4; }}
        If (Late(40) != Robix.Interop.Foreign.CallbackRejected()) {{ Return 5; }}
        If (Invoke(FunctionAddress(Callback), -9) != -7) {{ Return 6; }}
        Return 42;
    }}
}}
'''
    source.write_text(program, encoding="utf-8")
    command(interpreter, source, "--Verify")
    ir = work / "Foreign.ll"
    command(compiler, source, ir, "--Emit", "IR")
    lowered = ir.read_text(encoding="utf-8")
    assert "ptr nocapture" in lowered and "constant [3 x i16]" in lowered
    assert "thread_local global i1 false" in lowered and "ret i32 -1" in lowered
    command(compiler, source, executable)
    command(executable, status=42)

    for invalid, diagnosis in (
        (program.replace('Utf8CString(String("é"))', 'Utf8CString("é")'), "Native007"),
        (program.replace("Invoke(FunctionAddress(Callback), 40)", "Invoke(handle, 40)"), "Native008"),
        (program.replace("Unsafe Extern Function Late(input: Int32): Int32;",
                         "Unsafe Extern Function Late(input: Int32): Int32; ForeignContract Late = Borrows;"), "Native008"),
        (program.replace("Unsafe Extern Function Worker", "Extern Function Worker"), "Native008"),
        (program.replace("Unsafe Extern Function Late(input: Int32): Int32;",
                         "Unsafe Extern Function Late(input: Int32): Int32 Throws Int32;"), "Throws requires"),
        ("Class CxxObject { Var value: Int32; } Extern Function Bad(value: CxxObject): Void; "
         "Function Main(): Int32 => 0;", "Unsupported C ABI type"),
    ):
        source.write_text(invalid, encoding="utf-8")
        for tool in (compiler, interpreter):
            result = command(tool, source, "--Verify", status=1)
            assert diagnosis in result.stderr, result.stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("C bridge, borrowed inputs, UTF strings, nullable handles and callback boundaries verified.")
