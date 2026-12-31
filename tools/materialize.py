"""Build a fresh isolated checkout of the exact source tree; no network or renderer."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
META = json.loads((ROOT / "source-lock.json").read_text(encoding="utf-8"))

def git(repo, *args):
    return subprocess.check_output(
        ["git", "-C", str(repo), *args], text=True, encoding="utf-8"
    ).strip()

def source(rel):
    """Engine sources live in src/, every other changed engine file in overlay/."""
    return ROOT / rel if rel.startswith("src/") else ROOT / "overlay" / rel

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", type=Path, default=ROOT / "upstream")
    parser.add_argument("--dest", type=Path, default=ROOT / ".work" / "engine")
    parser.add_argument("--check", action="store_true", help="Check overlay bytes without writing files")
    args = parser.parse_args()
    for rel, expected in META["files"].items():
        if Path(rel).parts[0] not in ("src", "docs", "scripts", "tools") or ".." in Path(rel).parts or "\\" in rel:
            raise SystemExit("Invalid source path in lock: " + rel)
        if hashlib.sha256(source(rel).read_bytes()).hexdigest() != expected:
            raise SystemExit("Overlay differs from lock: " + rel)
    if args.check:
        print(f"Verified {len(META['files'])} overlay files.")
        return
    base, dest = args.upstream.resolve(), args.dest.resolve()
    if not (base / ".git").exists():
        raise SystemExit("Missing upstream checkout: run git submodule update --init --depth 1 upstream")
    if git(base, "rev-parse", META["base"] + "^{tree}") != META["base_tree"]:
        raise SystemExit("Upstream tree does not match lock.")
    if dest.exists():
        raise SystemExit(f"Destination already exists: {dest}. Choose another empty path with --dest.")
    dest.mkdir(parents=True)
    git(dest, "init", "-q")
    git(dest, "config", "core.autocrlf", "false")
    git(dest, "fetch", "-q", "--depth=1", "--no-tags", base.as_uri(), META["base"])
    git(dest, "checkout", "-q", "--detach", "FETCH_HEAD")
    for rel in META["files"]:
        target = dest / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source(rel), target)
    git(dest, "add", "--", *META["files"])
    tree = git(dest, "write-tree")
    if tree != META["candidate_tree"]:
        raise SystemExit("Materialization did not reproduce the benchmarked engine tree: " + tree)
    for name in ("spheres", "fog"):
        target = dest / "src" / "examples" / "studies" / ("b3d_" + name + ".blood")
        if target.exists():
            raise SystemExit("Fixture name collides with existing upstream source.")
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / "fixtures" / (name + ".blood"), target)
    extra = "src/host/tests/curved_thin_cornea_v2_tests.blood"
    shutil.copyfile(ROOT / extra, dest / extra)
    print("Verified engine tree:", tree)
    print("Added two synthetic fixtures and one optical test (outside the engine fingerprint).")
    print("Build directory:", dest)

if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError) as err:
        sys.exit(str(err))
