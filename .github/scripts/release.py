"""Select the next Robix version and publish verified native distributions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from release_notes import render


VERSION = re.compile(r"v?((?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){3})\Z")
ARCHIVE_FORMATS = {
    "WindowsX64": ("zip", ".zip"),
    "WindowsARM64": ("zip", ".zip"),
    "LinuxX64": ("gztar", ".tar.gz"),
    "LinuxARM64": ("gztar", ".tar.gz"),
}


def latest_release(releases):
    versions = [
        (tuple(map(int, match[1].split("."))), release["tag_name"])
        for release in releases
        if not release["draft"] and (match := VERSION.fullmatch(release["tag_name"]))
    ]
    return max(versions, default=((0, 0, 0, -1), None))


def next_version(releases):
    published, _ = latest_release(releases)
    return ".".join(map(str, (*published[:3], published[3] + 1)))


def gh_json(*arguments, data=None):
    result = subprocess.run(["gh", *arguments], check=True, capture_output=True,
                            input=json.dumps(data) if data is not None else None, encoding="utf-8")
    return json.loads(result.stdout)


def releases(repository):
    pages = gh_json("api", "--paginate", "--slurp", f"repos/{repository}/releases?per_page=100")
    return [release for page in pages for release in page]


def published_by_run(history, marker):
    return any(not row["draft"] and marker in (row.get("body") or "").splitlines() for row in history)


def checksum_line(archive):
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    return f"{digest}  {archive.name}\n"


def archive_distribution(version, target, assets_dir, distribution):
    manifest = json.loads((distribution / "Shared/Distribution.json").read_text(encoding="utf-8"))
    if (manifest["Target"], manifest["ToolchainRelease"]) != (target, version):
        raise RuntimeError(f"The staged distribution must match {target} and Robix {version}.")
    assets_dir.mkdir(parents=True, exist_ok=True)
    archive = Path(shutil.make_archive(str(assets_dir / f"Robix-{version}-{target}"),
                                      ARCHIVE_FORMATS[target][0],
                                      root_dir=distribution.parent, base_dir=distribution.name))
    archive.with_suffix(archive.suffix + ".sha256").write_text(checksum_line(archive), encoding="ascii")


def verified_assets(version, assets_dir):
    assets = []
    for target, (_, suffix) in ARCHIVE_FORMATS.items():
        archive = assets_dir / f"Robix-{version}-{target}{suffix}"
        checksum = assets_dir / f"{archive.name}.sha256"
        if not archive.is_file() or not checksum.is_file() or not archive.stat().st_size:
            raise RuntimeError(f"The verified release archive and checksum for {target} are required.")
        if checksum.read_text(encoding="ascii").splitlines() != checksum_line(archive).splitlines():
            raise RuntimeError(f"Release archive checksum does not match for {target}.")
        assets.extend((str(archive), str(checksum)))
    return assets


def publish(repository, version, assets_dir, marker):
    history = releases(repository)
    if published_by_run(history, marker):
        print("This workflow run already published its release.")
        return
    if next_version(history) != version:
        raise RuntimeError("The planned version has changed. Re-run all workflow jobs to rebuild it.")

    assets = verified_assets(version, assets_dir)

    endpoint = f"repos/{repository}/releases"
    stamp = f"robix-draft-{os.environ['GITHUB_RUN_ID']}-{os.environ['GITHUB_RUN_ATTEMPT']}"
    target = os.environ["GITHUB_SHA"]
    tag = f"v{version}"
    title = f"Robix {version}"
    _, previous = latest_release(history)
    body = f"{marker}\n\n{render(repository, target, previous)}"
    draft = gh_json("api", "--method", "POST", endpoint, "--input", "-", data={
        "tag_name": stamp, "target_commitish": target, "name": title, "body": body, "draft": True,
    })
    subprocess.run(["gh", "release", "upload", stamp, *assets, "--repo", repository], check=True)

    # The versioned tag is assigned only after every target's assets have been uploaded.
    refs = gh_json("api", f"repos/{repository}/git/matching-refs/tags/{tag}")
    if any(ref["ref"] == f"refs/tags/{tag}" for ref in refs) or next_version(releases(repository)) != version:
        raise RuntimeError(f"Release tag {tag} was claimed while uploading. The draft remains unpublished.")
    gh_json("api", "--method", "PATCH", f"{endpoint}/{draft['id']}", "--input", "-", data={
        "tag_name": tag, "target_commitish": target, "draft": False,
    })
    print(f"Published {title}.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("operation", choices=("plan", "stamp", "archive", "publish"))
    parser.add_argument("--version")
    parser.add_argument("--target", choices=ARCHIVE_FORMATS)
    parser.add_argument("--assets", type=Path, default=Path("Build/CI/Assets"))
    args = parser.parse_args()
    if args.operation != "plan" and (not args.version or
        not VERSION.fullmatch(f"v{args.version}")):
        parser.error("--version requires four canonical numeric components")
    if args.operation in {"plan", "publish"}:
        repository = os.environ["GITHUB_REPOSITORY"]
        marker = f"<!-- robix-release-run:{os.environ['GITHUB_RUN_ID']} -->"
        if args.operation == "plan":
            history = releases(repository)
            skip = published_by_run(history, marker)
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
                output.write(f"version={next_version(history)}\nskip={str(skip).lower()}\n")
        else:
            publish(repository, args.version, args.assets, marker)
    elif args.operation == "stamp":
        sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Bootstrap"))
        import Release

        Release.version_key(args.version)
        Release.DESCRIPTOR.write_text(Release.descriptor({**Release.METADATA,
            "ToolchainRelease": args.version, "ReleaseChannel": "Production"}), encoding="utf-8")
    else:
        if not args.target:
            parser.error("--target is required when archiving a distribution")
        archive_distribution(args.version, args.target, args.assets, Path("Build/CI/Package/Robix"))


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        print(error.stderr or error, file=sys.stderr)
        raise SystemExit(1) from error
    except (OSError, RuntimeError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
