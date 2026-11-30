#!/usr/bin/env bash
# Write the computed version into the compiler sources for one build, then put
# those sources back. The recorded number in VERSION stays the baseline.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
sources=(Robix.rx Robixc.rx ProjectSystem.rx)

stamp_apply() {
    local version anchor
    version="$(bash "$root/.github/scripts/version.sh")"
    anchor="$(tr -d '[:space:]' < "$root/VERSION")"
    if [[ "$version" == "$anchor" ]]; then
        return 0
    fi
    python3 - "$root" "$anchor" "$version" "${sources[@]}" <<'PY'
import pathlib, sys
root = pathlib.Path(sys.argv[1])
anchor = sys.argv[2].encode("ascii")
version = sys.argv[3].encode("ascii")
files = []
for name in sys.argv[4:]:
    path = root / name
    data = path.read_bytes()
    if anchor not in data:
        raise SystemExit(f"{name} does not contain the VERSION baseline {anchor.decode('ascii')}")
    files.append((name, path, data))
for name, path, data in files:
    backup = path.with_name(name + ".versionbak")
    if not backup.exists():
        backup.write_bytes(data)
    path.write_bytes(data.replace(anchor, version))
PY
}

stamp_restore() {
    python3 - "$root" "${sources[@]}" <<'PY'
import pathlib, sys
root = pathlib.Path(sys.argv[1])
for name in sys.argv[2:]:
    path = root / name
    backup = path.with_name(name + ".versionbak")
    if backup.exists():
        path.write_bytes(backup.read_bytes())
        backup.unlink()
PY
}

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    case "${1:-}" in
        apply) stamp_apply ;;
        restore) stamp_restore ;;
        *)
            echo "usage: stamp-version.sh apply|restore" >&2
            exit 1
            ;;
    esac
fi
