"""Native optimization settings. All profiles share the verified input IR."""
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import subprocess

from Formats import FormatError


def dispatch(build, baseline, optimized, report):
    import Targets

    row = json.loads(report.read_text(encoding="utf-8"))
    if not isinstance(row, dict) or row.get("Cpu") != "Generic" or row.get("Kind") != "executable":
        raise FormatError("processor dispatch requires an executable report for Generic CPU plus explicit features")
    names = row.get("RequiredFeatures")
    target_name = row.get("Target")
    target = Targets.TARGETS.get(target_name) if isinstance(target_name, str) else None
    if not target or not isinstance(names, list) or any(not isinstance(name, str) for name in names):
        raise FormatError("invalid processor report")
    requirements = Targets.feature_settings(target, ",".join("+" + name for name in names))
    if row.get("Artifact") != optimized.name or row.get("Sha256") != hashlib.sha256(optimized.read_bytes()).hexdigest():
        raise FormatError("processor report does not match the optimized executable")
    hardware = Targets.detect_hardware(build)
    selected = optimized if hardware["Host"] == target.name and all(
        hardware["Extensions"].get(name, False) for name in requirements) else baseline
    return selected.resolve(strict=True)

# Development intentionally preserves the bootstrap's usual code-generation level.
PRESETS = {
    "Debug": ("O0", None, "None"),
    "Development": ("O1", None, "Default"),
    "Release": ("O2", "default<O2>", "Aggressive"),
    "MinSize": ("Oz", "default<Oz>", "Default"),
    "RealTime": ("O2", "default<O2>", "Aggressive"),
}


@dataclass(frozen=True)
class NativeOptions:
    profile: str = "Development"
    cpu: str = "Generic"
    lto: bool = False
    profile_generate: bool = False
    profile_use: Path | None = None
    features: str = ""
    relocation: str = "Auto"
    pie: str = "Auto"
    code_model: str = "Default"

    def effective_relocation(self, freestanding):
        return ("Static" if freestanding else "PIC") if self.relocation == "Auto" else self.relocation

    def effective_pie(self, freestanding):
        if self.pie == "Auto" and not freestanding and self.effective_relocation(False) == "Static":
            return "Off"
        return self.pie

    def validate(self, emit, freestanding):
        if self.profile not in PRESETS:
            raise FormatError("unknown native profile")
        if self.profile_generate and self.profile_use:
            raise FormatError("ProfileGenerate and ProfileUse are mutually exclusive")
        if self.profile_use and not self.profile_use.is_file():
            raise FormatError(f"profile data does not exist: {self.profile_use}")
        if (self.lto or self.profile_generate or self.profile_use) and emit != "executable":
            raise FormatError("LTO and profiling require executable output")
        if (self.profile_generate or self.profile_use) and (freestanding or self.profile == "RealTime"):
            raise FormatError("profiling requires a hosted non-real-time profile")
        if self.relocation not in {"Auto", "Static", "PIC"} or self.pie not in {"Auto", "On", "Off"}:
            raise FormatError("Relocation requires Auto, Static or PIC and PIE requires Auto, On or Off")
        if self.pie != "Auto" and emit not in {"executable", "raw", "image"}:
            raise FormatError("PIE applies to executable output")
        if self.pie == "On" and (freestanding or self.effective_relocation(freestanding) != "PIC"):
            raise FormatError("PIE On requires hosted executable output and PIC relocation")
        if emit == "shared" and self.effective_relocation(freestanding) != "PIC":
            raise FormatError("shared libraries require PIC relocation")
        if self.code_model not in {"Default", "Small", "Large"}:
            raise FormatError("CodeModel must be Default, Small or Large")
        if self.code_model == "Large" and self.effective_relocation(freestanding) != "Static":
            raise FormatError("Large code model requires static relocation on an ELF target")

    @property
    def clang_backend(self):
        return self.lto or self.profile_generate or self.profile_use is not None

    @property
    def eliminate_unused(self):
        return self.profile in {"Release", "MinSize"}

    def optimize(self, ir, work):
        passes = PRESETS[self.profile][1]
        if not passes or self.clang_backend:
            return ir
        result = work / "optimized.ll"
        subprocess.run(["opt", f"-passes=verify,{passes},verify", "-S", ir, "-o", result], check=True)
        return result

    def native_placement(self, freestanding):
        return ["--Relocation", self.effective_relocation(freestanding), "--CodeModel", self.code_model]

    def object_command(self, emitter, ir, output, *, freestanding=False, windows=False):
        opt = PRESETS[self.profile]
        if not self.clang_backend:
            return [emitter, ir, output, opt[2], "Generic", *self.processor_flags(),
                    *self.native_placement(freestanding),
                    *(("--FunctionSections", "On") if self.eliminate_unused else ())]
        command = ["clang", "-" + opt[0]]
        if self.eliminate_unused:
            command += ["-ffunction-sections", "-fdata-sections"]
        if self.cpu == "Native":
            command += ["-march=native"]
        if self.effective_relocation(freestanding) == "Static":
            command += ["-fno-pic", "-fno-pie"]
        elif not windows and self.relocation == "PIC":
            command.append("-fPIC")
        if self.code_model != "Default":
            command.append("-mcmodel=" + self.code_model.lower())
        if self.lto:
            command += ["-flto=full"]
        if self.profile_generate:
            command += ["-fprofile-generate"]
        if self.profile_use:
            command += [f"-fprofile-use={self.profile_use.resolve()}", "-Werror=profile-instr-out-of-date"]
        return [*command, "-c", ir, "-o", output]

    def linker_flags(self, platform_flags):
        flags = list(platform_flags)
        if self.lto:
            if "-fuse-ld=lld" not in flags:
                flags += ["-fuse-ld=lld"]
            flags += ["-flto=full"]
        if self.profile_generate:
            flags += ["-fprofile-generate"]
        return flags

    def processor_flags(self):
        return ["--Cpu", self.cpu, "--Features", self.features] if self.cpu != "Generic" or self.features else []
