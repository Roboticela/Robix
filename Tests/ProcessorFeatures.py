"""Check feature selection, conditional builds and runtime dispatch."""
import json
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Performance
import Targets
from Formats import native_artifacts


def verify(build, work):
    work.mkdir()
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    emitter, compiler = (Layout.tool(build, name) for name in ("EmitObject", "Robixc"))
    host = Targets.host_identity().platform

    def invoke(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result.stdout if status == 0 else result.stderr

    def managed(*args, status=0):
        return invoke(*cli, *args, status=status)

    baseline = json.loads(managed("platforms"))["ProcessorSelection"]
    assert baseline["Portability"] == "Portable" and "SSE2" in baseline["EnabledFeatures"]
    assert json.loads(invoke(emitter, "--TargetInfo", "--Cpu", "haswell"))["Cpu"] == "haswell"
    assert json.loads(managed("platforms", "--Cpu", "Native"))["ProcessorSelection"]["Portability"] == "HostOptimized"
    assert "cross-compilation" in managed("platforms", "--Target", "LinuxARM64", "--Cpu", "Native", status=1)
    arm = json.loads(invoke(emitter, "--TargetInfo", "--Target", "LinuxARM64", "--Features", "+SVE,-CRC"))
    assert {"+fp-armv8", "+neon", "+sve", "-crc"} <= set(arm["Features"].split(","))
    for feature in ("+Bogus", "+AVX2,-AVX", "+AVX,+AVX", "+AVX,"):
        assert "Target004" in invoke(emitter, "--TargetInfo", "--Features", feature, status=1)
        assert "Target004" in managed("platforms", "--Features", feature, status=1)
    assert "Target004" in invoke(emitter, "--TargetInfo", "--Target", "LinuxARM64", "--Features", "-FP", status=1)
    vector = work / "Vector.ll"
    vector.write_text("""define void @add_vector(ptr %out, ptr %left, ptr %right) {
    %a = load <8 x i32>, ptr %left, align 1
    %b = load <8 x i32>, ptr %right, align 1
    %sum = add <8 x i32> %a, %b
    store <8 x i32> %sum, ptr %out, align 1
    ret void
}
""", encoding="ascii")
    for target, flags, instruction in (("LinuxX64", "", "paddd"), ("LinuxX64", "+AVX2", "vpaddd"),
                                       ("LinuxARM64", "+AdvSIMD", ".4s")):
        assembly = work / "Vector.s"
        invoke(emitter, "--Assembly", vector, assembly, "--Target", target, "--Features", flags)
        text = assembly.read_text(encoding="ascii")
        assert instruction in text
        if not flags:
            assert "vpaddd" not in text and "%ymm" not in text

    source = work / "Program.rx"
    source.write_text("Function Main(): Int32 { Return 0; }\n", encoding="ascii")
    for driver, mode, name in (([compiler], "IR", "Direct.ll"), (cli + ["compile"], "ir", "Managed.ll")):
        output = work / name
        invoke(*driver, source, output, "--Emit", mode, "--Features", "+AVX2,-AVX512F")
        ir = output.read_text(encoding="ascii")
        assert all(feature in ir for feature in ("+avx", "+avx2", "-avx512f"))
    assert "Target004" in invoke(compiler, source, "--Verify", "--Features", "+Bogus", "--Json", status=1)

    project = work / "Choice.rxp"
    project.write_text('Project Choice { Artifact Optional { Entry = "Program.rx"; Emit = "Object"; '
                       'ForProcessorFeature = "AVX2"; } }', encoding="ascii")
    assert "Choice/Optional" not in managed("build", project)
    project.write_text(project.read_text().replace('Project Choice {', 'Project Choice { ProcessorFeatures = "+AVX2";'))
    assert "Choice/Optional Built" in managed("build", project)
    provider = work / "Provider.rx"
    provider.write_text("Function Answer(): Int32 { Return 42; }", encoding="ascii")
    project.write_text('Project Choice { Artifact Library { Entry = "Provider.rx"; Emit = "Object"; '
                       'ProcessorFeatures = "+AVX2"; } Artifact Main { Entry = "Program.rx"; '
                       'Emit = "Executable"; LinkArtifact = "Library"; } }', encoding="ascii")
    assert "does not satisfy Library's processor requirements" in managed("build", project, status=1)
    project.unlink()

    suffix = "Static.lib" if host.system == "Windows" else "a"
    package = {"NativeArtifact": {"Support": {"File": f"Math.{host.name}.{suffix}", "Role": "Static",
                                             "TargetName": host.name, "RequireFeature": ["AVX2"]}}}
    assert next(iter(native_artifacts(package)))["RequireFeature"] == ["AVX2"]

    primary = work / Layout.binary_name("Baseline")
    variant = work / Layout.binary_name("Optimized")
    report = work / "Processor.json"
    managed("compile", source, primary)
    managed("compile", source, variant, "--Features", "+AVX2", "--ProcessorReport", report)
    receipt = json.loads(report.read_text(encoding="utf-8"))
    assert receipt["RequiredFeatures"] == ["AVX", "AVX2"] and receipt["Artifact"] == variant.name
    for enabled, selected in ((False, primary), (True, variant)):
        with patch.object(Targets, "detect_hardware", return_value={
            "Host": host.name, "Extensions": {"AVX": enabled, "AVX2": enabled}
        }):
            assert Performance.dispatch(build, primary, variant, report) == selected
    managed("processor-dispatch", primary, variant, report)
    report.write_text(json.dumps({**receipt, "Sha256": "0" * 64}), encoding="utf-8")
    assert "does not match" in managed("processor-dispatch", primary, variant, report, status=1)


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("CPU modes, feature lowering, conditional artifacts and runtime dispatch passed")
