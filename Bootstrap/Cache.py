"""Generated cache layout and checksummed, disposable receipts."""
import hashlib
import json
from pathlib import Path
import re

from Formats import FormatError


VERSION = 1
CATEGORIES = (
    "LexicalAnalysis", "SyntaxTree", "SymbolResolution", "Verification", "OwnershipVerification",
    "LifetimeAnalysis", "MemoryGrowthAnalysis", "SyntaxExpansion", "Tests", "Objects", "Linking", "Tasks",
)
DIGEST = re.compile(r"[0-9a-f]{64}\Z")


def location(category, *parts):
    if category not in CATEGORIES or any(part in {"", ".", ".."} or Path(part).name != part for part in parts):
        raise FormatError("invalid generated cache path")
    return Path("Cache", category, *parts)


def checksum(value):
    encoded = json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode()
    return hashlib.sha256(encoded).hexdigest()


def receipt(key, value):
    header = {"Version": VERSION, "Key": key, "Value": value}
    return {**header, "Checksum": checksum(header)}


def read(path, key):
    try:
        if path.is_symlink() or not path.is_file() or path.stat().st_size > 4 * 1024 * 1024:
            return None
        record = json.loads(path.read_bytes())
        if (not isinstance(record, dict) or set(record) != {"Version", "Key", "Value", "Checksum"} or
                record["Version"] != VERSION or record["Key"] != key or not isinstance(record["Value"], dict)):
            return None
        value = record["Value"]
        if record != receipt(key, value):
            return None
        return value
    except (OSError, ValueError, RecursionError):
        return None


def clear(build):
    """Remove receipt files from an already guarded Build directory."""
    root = build / "Cache"
    files = []
    directories = []
    for path in root.rglob("*"):
        if path == root / "ActiveBuild":
            continue
        if path.is_symlink() or path.resolve() != path or not path.is_relative_to(root):
            raise FormatError(f"cannot clear linked cache entry {path}")
        if path.is_dir():
            directories.append(path)
        elif path.is_file() and path.suffix in {".json", ".cache"}:
            files.append(path)
        else:
            raise FormatError(f"cannot clear non-cache file {path}")
    for path in files:
        path.unlink()
    for path in sorted(directories, key=lambda item: len(item.parts), reverse=True):
        path.rmdir()
    return len(files)
