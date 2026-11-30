#!/usr/bin/env bash
# Number a release after every toolchain archive is already built.
# The compile jobs keep the recorded VERSION. This step is the one that advances it.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
dist="${1:-$root/dist}"
version="$(bash "$root/.github/scripts/version.sh")"

python3 - "$dist" "$version" <<'PY'
import json
import pathlib
import sys
import zipfile

dist = pathlib.Path(sys.argv[1])
version = sys.argv[2]
text = (version + "\n").encode("ascii")
archives = sorted(dist.glob("robix-*.zip"))
vsix_files = sorted(dist.glob("*.vsix"))
if not archives:
    raise SystemExit("no toolchain archives are ready for a release")

def rewrite(path, replace):
    temporary = path.with_suffix(path.suffix + ".tmp")
    with zipfile.ZipFile(path, "r") as source, zipfile.ZipFile(temporary, "w") as output:
        seen = False
        for info in source.infolist():
            name = info.filename.replace("\\", "/")
            payload = source.read(info)
            updated = replace(name, payload)
            if updated is not None:
                payload = updated
                seen = True
            clone = zipfile.ZipInfo(filename=info.filename, date_time=info.date_time)
            clone.compress_type = info.compress_type
            clone.external_attr = info.external_attr
            clone.flag_bits = info.flag_bits
            output.writestr(clone, payload)
        if not seen:
            raise SystemExit(f"{path.name} has no version entry")
    temporary.replace(path)

for archive in archives:
    windows = archive.name.startswith("robix-windows-")
    suffix = ".exe" if windows else ""
    with zipfile.ZipFile(archive, "r") as packed:
        recorded = packed.read("Robix/VERSION.txt").decode("ascii").strip()
        if recorded != version:
            raise SystemExit(f"{archive.name} records version {recorded}, expected {version}")
        for tool, label in (("Robix", "interpreter"), ("Robixc", "compiler")):
            member = f"Robix/Bin/{tool}{suffix}"
            binary = packed.read(member)
            if f"{tool} {version}".encode("ascii") not in binary:
                raise SystemExit(f"{archive.name} {label} does not report version {version}")

    def replace_archive(name, payload, text=text):
        if name == "Robix/VERSION.txt":
            return text
        return None
    rewrite(archive, replace_archive)

for vsix in vsix_files:
    def replace_vsix(name, payload, version=version):
        if name == "extension/package.json":
            manifest = json.loads(payload.decode("utf-8"))
            manifest["version"] = version
            return (json.dumps(manifest, indent=4) + "\n").encode("utf-8")
        if name == "extension.vsixmanifest":
            body = payload.decode("utf-8")
            marker = 'Id="Robix" Version="'
            start = body.find(marker)
            if start < 0:
                raise SystemExit(f"{name} has no Robix identity")
            start += len(marker)
            end = body.find('"', start)
            return (body[:start] + version + body[end:]).encode("utf-8")
        return None
    rewrite(vsix, replace_vsix)
PY

printf '%s\n' "$version"
