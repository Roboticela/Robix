"""Build and verify the native Robix bootstrap.

Recovery: install matching clang, clang++, llvm-config, LLVM C headers/library
and your platform linker/SDK. Windows builds use lld-link. Run
    python Bootstrap/Build.py build
to regenerate all stages from tracked source in Build/Bootstrap. No previous
Robix executable is needed. Use --build-dir to select another output tree.
    python Bootstrap/Build.py compile input.rx output.exe
uses the self-hosted frontend. Add --edition1-seed for the broader original
edition-1 grammar. Run 'verify' for two independent builds and native checks.

The ordered source units below define the self-hosting translation unit.
Its subset is ASCII functions, extern functions, typed parameters, Int32,
Bool, Ptr, immutable locals, calls, printable unescaped string literals,
If, While and Return. The compiler reads stdin and writes GNU C11 to stdout.
Clang type-checks that intermediate and lowers it to LLVM IR. EmitObject uses
the native LLVM target through its C API. Host.c supplies the bootstrap I/O
and text primitives. Python orchestrates builds only.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / "Bootstrap"
UNITS = [ROOT / "Packages/Builtin/BootstrapText.rx", ROOT / "Source/SelfHost/Compiler.rx"]
WINDOWS = os.name == "nt"
EXT = ".exe" if WINDOWS else ""
LINK = ["-fuse-ld=lld", "-Wl,/Brepro"] if WINDOWS else []
CFLAGS = ["-std=gnu11", "-O2", "-Werror=implicit-function-declaration",
          "-Werror=return-type", "-Werror=int-conversion", "-Werror=incompatible-pointer-types"]


def run(args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)


def tool_info(*flags):
    return subprocess.check_output(["llvm-config", *flags], text=True).strip()


def exe(directory, name):
    return directory / (name + EXT)


def lower(source, directory, includes=()):
    ir = directory / "module.ll"
    run(["clang", *CFLAGS, *includes, "-x", "c", "-", "-S", "-emit-llvm", "-o", ir], input=source)
    return ir


def native(ir, output, build, work):
    obj = work / "module.o"
    run([exe(build, "EmitObject"), ir, obj])
    run(["clang", obj, build / "Host.o", *LINK, "-o", output])


def translate(frontend, source, path=None):
    env = os.environ.copy()
    env.pop("ROBIX_SOURCE_PATH", None)
    env.pop("ROBIX_PROJECT_MANIFESTS", None)
    if path:
        path = path.resolve()
        env["ROBIX_SOURCE_PATH"] = path.as_posix()
        for directory in path.parents:
            manifests = sorted(p.as_posix() for p in directory.glob("*.rxp") if p.is_file())
            if manifests:
                env["ROBIX_PROJECT_MANIFESTS"] = "\n".join(manifests)
                break
    return run([frontend], input=source, stdout=subprocess.PIPE, env=env).stdout


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(directory):
    directory.mkdir(parents=True, exist_ok=True)
    flags = ([str(Path(tool_info("--libdir")) / "LLVM-C.lib")] if WINDOWS else
             shlex.split(tool_info("--link-shared", "--ldflags", "--libs", "--system-libs")))
    run(["clang", HERE / "EmitObject.c", "-I", tool_info("--includedir"), *flags,
         *LINK, "-o", exe(directory, "EmitObject")])
    run(["clang++", "-std=c++17", "-O2", ROOT / "Source/Robixc.cpp", *LINK,
         "-o", exe(directory, "Seed")])
    # Feeding bytes on stdin avoids embedding checkout/build paths in IR.
    source = b"\n".join(unit.read_bytes() for unit in UNITS)
    unit = directory / "Compiler.rx"
    unit.write_bytes(source)
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        work = Path(tmp)
        host_ir = lower((HERE / "Host.c").read_bytes(), work, ["-I", ROOT / "Source"])
        (directory / "Host.ll").write_bytes(host_ir.read_bytes())
        run([exe(directory, "EmitObject"), host_ir, directory / "Host.o"])
        ir = work / "module.ll"
        run([exe(directory, "Seed"), unit, ir])
        frontend = exe(directory, "Stage1")
        native(ir, frontend, directory, work)
        for name in ["Stage2", "Robixc"]:
            generated = translate(frontend, source)
            (directory / (name + ".c")).write_bytes(generated)
            frontend = exe(directory, name)
            native(lower(generated, work), frontend, directory, work)
    artifacts = ["Compiler.rx", "Stage2.c", "Robixc.c", "Host.ll", "Host.o"]
    artifacts += [name + EXT for name in ("Seed", "EmitObject", "Stage1", "Stage2", "Robixc")]
    hashes = {name: digest(directory / name) for name in artifacts}
    if hashes["Stage2.c"] != hashes["Robixc.c"] or hashes["Stage2" + EXT] != hashes["Robixc" + EXT]:
        raise RuntimeError("self-compilation failed to reach a native fixed point")
    manifest = {"llvm": tool_info("--version"), "target": tool_info("--host-target"), "sha256": hashes}
    (directory / "Hashes.json").write_text(json.dumps(manifest, indent=2) + "\n")
    return manifest


def program_ir(source, build_dir, work, seed):
    if seed:
        ir = work / "module.ll"
        run([exe(build_dir, "Seed"), source, ir])
        return ir
    return lower(translate(exe(build_dir, "Robixc"), source.read_bytes(), source), work)


def interpret_program(source, build_dir, seed=False):
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        ir = program_ir(source, build_dir, work, seed)
        linked = work / "program.bc"
        run(["llvm-link", "--only-needed", ir, build_dir / "Host.ll", "-o", linked])
        executable_ir = work / "interpreted.bc"
        run(["opt", "-passes=default<O2>", linked, "-o", executable_ir])
        return subprocess.run(["lli", "--force-interpreter", executable_ir]).returncode


def compile_program(source, output, build_dir, seed=False):
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        ir = program_ir(source, build_dir, work, seed)
        result = exe(work, "program")
        native(ir, result, build_dir, work)
        os.replace(result, output)


def verify():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        first = root / "first"
        expected = build(first)
        independent = build(root / "independent")
        for artifact, checksum in expected["sha256"].items():
            if independent["sha256"][artifact] != checksum:
                raise RuntimeError("independent clean builds differ for " + artifact)
        for name, status, seed in [("Bootstrap", 42, False), ("ExitStatus", 42, False),
                                   ("ObjectExitCode", 7, True), ("Functions", 42, True)]:
            app = exe(root, "example")
            compile_program(ROOT / "Examples" / (name + ".rx"), app, first, seed)
            if subprocess.run([app]).returncode != status:
                raise RuntimeError("incorrect native result: " + name)
        for invalid in [b"Function Main(): Int32 { Return 2147483648; }",
                        b"Function Main(): Int32 { Return Main(1 2); }"]:
            rejected = subprocess.run([exe(first, "Robixc")], input=invalid, capture_output=True)
            if rejected.returncode == 0:
                raise RuntimeError("accepted invalid seed syntax")
        invalid_type = b"Function Main(): Int32 { Return True; }"
        generated = translate(exe(first, "Robixc"), invalid_type)
        rejected = subprocess.run(["clang", *CFLAGS, "-x", "c", "-", "-fsyntax-only"],
                                  input=generated, capture_output=True)
        if rejected.returncode == 0:
            raise RuntimeError("accepted Bool as Int32")
        print(json.dumps(expected, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "Build/Bootstrap")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("build")
    sub.add_parser("verify")
    compile_cmd = sub.add_parser("compile")
    compile_cmd.add_argument("source", type=Path)
    compile_cmd.add_argument("output", type=Path)
    compile_cmd.add_argument("--edition1-seed", action="store_true")
    interpret_cmd = sub.add_parser("interpret", help="run a Robix source file using the LLVM interpreter")
    interpret_cmd.add_argument("source", type=Path)
    interpret_cmd.add_argument("--edition1-seed", action="store_true")
    args = parser.parse_args()
    if args.command == "build":
        print(json.dumps(build(args.build_dir.resolve()), indent=2))
    elif args.command == "verify":
        verify()
    elif args.command == "interpret":
        raise SystemExit(interpret_program(args.source, args.build_dir.resolve(), args.edition1_seed))
    else:
        compile_program(args.source, args.output.resolve(), args.build_dir.resolve(), args.edition1_seed)


if __name__ == "__main__":
    main()
