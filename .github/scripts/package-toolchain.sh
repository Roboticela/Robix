#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
stage="$root/dist/Robix"
bash "$root/.github/scripts/build-host.sh"
bash "$root/.github/scripts/stage-layout.sh" "$stage" linux-x64 \
    "$root/Build/Compiler/Robix.app" \
    "$root/Build/Compiler/Robixc.app" \
    "$root/Build/bootstrap/robix-run.app"
rm -rf "$root/Build/bootstrap"

folder="$(mktemp -d)"
cat > "$folder/Hello.rx" <<'EOF'
Import Robix.Core;

Public Function Main() -> Int
Explain {
    Description: "Print a greeting.";
    Processing: "Print the greeting.";
    Output: "Zero after the greeting.";
} {
    Print("Hello, Robix");
    Return 0;
}
EOF
cat > "$folder/Hello.test.rx" <<'EOF'
Test Main {
    Constraint: True;
    Processing: True;
    Output: True;
}
EOF
set +e
run_output=$("$stage/Bin/Robix" run "$folder/Hello.rx" 2>&1)
run_status=$?
set -e
printf '%s\n' "$run_output"
if [[ "$run_status" -ne 0 || "$run_output" != *"Hello, Robix"* ]]; then
    echo "error: Robix could not run the packaged program (exit ${run_status})" >&2
    exit 1
fi
cat > "$folder/Extra.rx" <<'EOF'
Package Robotics.Extra;

Public Function Extra() -> Int
Explain {
    Description: "Return one.";
    Processing: "Return the value.";
    Output: "The value one.";
} {
    Return 1;
}
EOF
cat > "$folder/Extra.test.rx" <<'EOF'
Test Extra {
    Constraint: True;
    Processing: True;
    Output: True;
}
EOF
(
    cd "$folder"
    "$stage/Bin/Robixc" Hello.rx Hello --target linux-x64
)
if [[ ! -f "$folder/Hello" ]]; then
    echo "error: Robixc did not write Hello" >&2
    exit 1
fi
chmod +x "$folder/Hello"
set +e
compiled_output=$("$folder/Hello" 2>&1)
compiled_status=$?
set -e
printf '%s\n' "$compiled_output"
if [[ "$compiled_status" -ne 0 || "$compiled_output" != *"Hello, Robix"* ]]; then
    echo "error: the program Robixc compiled did not run (exit ${compiled_status})" >&2
    exit 1
fi
rm -rf "$folder"

archive="$root/dist/robix-linux-x64.zip"
rm -f "$archive"
(
    cd "$root/dist"
    zip -r "robix-linux-x64.zip" Robix
)
file_list=$(unzip -l "$archive" | tr '\\' '/')
for required in 'Robix/README.md' 'Robix/LICENSE' 'Robix/Bin/Robix' 'Robix/Bin/Robixc' 'Robix/Library/Lexer.o' 'Robix/Library/Lexer.a' 'Robix/Library/Lexer.so' 'Robix/Packages/Builtin/Robix.Core/Robix.Core.rx' 'Robix/Packages/Builtin/Robix.Core/Robix.Core.o' 'Robix/Packages/Builtin/Robix.Core/Robix.Core.a' 'Robix/Packages/Builtin/Robix.Core/Robix.Core.so' 'Robix/Documentation/'; do
    if [[ "$file_list" != *"$required"* ]]; then
        echo "error: ${archive} is missing ${required}" >&2
        exit 1
    fi
done
echo "Packaged $archive"
if [[ "${SKIP_WINDOWS:-}" != "1" ]]; then
    bash "$root/.github/scripts/package-windows.sh"
fi
