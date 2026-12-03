"""Native optimization settings. All profiles share the verified input IR."""
from dataclasses import dataclass
from pathlib import Path
import subprocess

from Formats import FormatError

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

    def validate(self, emit, freestanding):
        if self.profile not in PRESETS or self.cpu not in {"Generic", "Native"}:
            raise FormatError("unknown native profile or CPU option")
        if self.profile_generate and self.profile_use:
            raise FormatError("ProfileGenerate and ProfileUse are mutually exclusive")
        if self.profile_use and not self.profile_use.is_file():
            raise FormatError(f"profile data does not exist: {self.profile_use}")
        if (self.lto or self.profile_generate or self.profile_use) and emit != "executable":
            raise FormatError("LTO and profiling require executable output")
        if (self.profile_generate or self.profile_use) and (freestanding or self.profile == "RealTime"):
            raise FormatError("profiling requires a hosted non-real-time profile")

    @property
    def clang_backend(self):
        return self.lto or self.profile_generate or self.profile_use is not None

    def frontend_flags(self):
        if self.profile == "Debug":
            return ["-O0"]
        if self.profile != "Development" or self.clang_backend:
            return ["-O0", "-Xclang", "-disable-O0-optnone"]
        return []

    def optimize(self, ir, work):
        passes = PRESETS[self.profile][1]
        if not passes or self.clang_backend:
            return ir
        result = work / "optimized.ll"
        subprocess.run(["opt", f"-passes=verify,{passes},verify", "-S", ir, "-o", result], check=True)
        return result

    def object_command(self, emitter, ir, output):
        opt = PRESETS[self.profile]
        if not self.clang_backend:
            return [emitter, ir, output, opt[2], self.cpu]
        command = ["clang", "-" + opt[0]]
        if self.cpu == "Native":
            command += ["-march=native"]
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

    def assembly_flags(self):
        level = {"None": "0", "Default": "2", "Aggressive": "3"}[PRESETS[self.profile][2]]
        return ["-O" + level, "-mcpu=" + ("native" if self.cpu == "Native" else "generic")]
