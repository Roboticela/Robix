"""Check the development checkout from any working directory."""
import json
import argparse
from pathlib import Path
import sys

BOOTSTRAP = Path(__file__).resolve().parents[1] / "Bootstrap"
sys.path.insert(0, str(BOOTSTRAP))
from Formats import FormatError
import Repository


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--Tracked", action="store_true", help="require all authoritative worktree files to be tracked")
    mode.add_argument("--Staged", action="store_true", help="check the staged changes for generated files and secrets")
    args = parser.parse_args()
    try:
        root = Repository.development_root(BOOTSTRAP)
        result = Repository.check_staged(root) if args.Staged else Repository.check_repository(root, tracked=args.Tracked)
        print(json.dumps(result, indent=2))
    except FormatError as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
