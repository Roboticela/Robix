#ifndef ROBIX_COMPILER_NATIVE_H
#define ROBIX_COMPILER_NATIVE_H

#include "VerifiedFrontend.h"

namespace robix::driver {
struct CompilationContext {
    const fs::path& base;
    const fs::path& work;
    const Options& options;
    const std::vector<fs::path>& nativeLibraries;
    fs::path ir;
    fs::path output;
};

void writeLLVM(const CompilationContext& context);
int optimizeLLVM(CompilationContext& context);
int emitObject(const CompilationContext& context, const fs::path& object, bool assembly = false);
int checkNativeArtifact(const CompilationContext& context, const fs::path& path, const std::string& kind);
int linkExecutable(const CompilationContext& context, const fs::path& object, const fs::path& executable);
int emitExecutable(const CompilationContext& context, const fs::path& object);
int emitStaticLibrary(const CompilationContext& context, const fs::path& object);
int emitSharedLibrary(const CompilationContext& context, const fs::path& object);
}

#endif
