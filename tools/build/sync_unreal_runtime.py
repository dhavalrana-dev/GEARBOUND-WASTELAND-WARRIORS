"""Stage runtime files for the Unreal client in unreal/Content/RuntimeData (gitignored).

The ART-B benchmark reads shared JSON and the review-only art at run time, as raw
files packed into the pak (DirectoriesToAlwaysStageAsUFS in DefaultGame.ini), so
review art never becomes a cooked asset. PNG files are copied as they are; WebP
files are converted to RGBA PNG with ffmpeg, which must be on PATH.

Run after editing shared data or the review art, and before packaging; --check
fails when the staged copy is missing or stale.

Usage:
    python -I tools/build/sync_unreal_runtime.py
    python -I tools/build/sync_unreal_runtime.py --check
"""

from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SHARED = ROOT / "shared"
ART = ROOT / "flutter" / "assets" / "review_only" / "art_benchmarks"
TARGET = ROOT / "unreal" / "Content" / "RuntimeData"
MANIFEST = TARGET / "manifest.json"

SHARED_FILES = [
    "art/projection.json",
    "art/ui_tokens.json",
    "configs/gear_rules.json",
    "gears/starter_gears.json",
    "enemies/enemies.json",
    "economy/shop.json",
    "economy/currencies.json",
    "events/progression_rewards.json",
    "missions/campaign_route.json",
    "waves/copperwash_01.json",
]


def route_missions() -> list[str]:
    """Every mission file shared/missions/campaign_route.json plays, in route order, without repeats."""
    route = json.loads((SHARED / "missions" / "campaign_route.json").read_text(encoding="utf-8"))
    seen: list[str] = []
    for node in route["nodes"]:
        if node["mission"] not in seen and node["mission"] not in SHARED_FILES:
            seen.append(node["mission"])
    return seen

ART_DIRS = ["characters", "copperwash", "gears", "rivet"]
ART_GLOBS = ["fx_*.png"]


def sources() -> list[tuple[Path, str]]:
    """(source, path relative to TARGET) in a stable order."""
    items = [(SHARED / name, "shared/" + name) for name in SHARED_FILES + route_missions()]
    art: list[Path] = []
    for folder in ART_DIRS:
        art += sorted(p for p in (ART / folder).iterdir() if p.suffix in (".png", ".webp"))
    for pattern in ART_GLOBS:
        art += sorted(ART.glob(pattern))
    for path in art:
        relative = path.relative_to(ART).with_suffix(".png").as_posix()
        items.append((path, "art/" + relative))
    return items


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def expected_manifest() -> dict[str, str]:
    return {target: digest(source) for source, target in sources()}


def check() -> int:
    if not MANIFEST.exists():
        print(f"{MANIFEST.relative_to(ROOT)} is missing; run tools/build/sync_unreal_runtime.py")
        return 1
    recorded = json.loads(MANIFEST.read_text(encoding="utf-8"))
    expected = expected_manifest()
    problems = [name for name in expected if recorded.get(name) != expected[name] or not (TARGET / name).exists()]
    problems += [name for name in recorded if name not in expected]
    if problems:
        for name in problems:
            print(f"stale: {name}")
        return 1
    print(f"Unreal runtime data is up to date ({len(expected)} files).")
    return 0


def sync() -> int:
    ffmpeg = shutil.which("ffmpeg")
    if TARGET.exists():
        shutil.rmtree(TARGET)
    manifest: dict[str, str] = {}
    for source, target in sources():
        out = TARGET / target
        out.parent.mkdir(parents=True, exist_ok=True)
        if source.suffix == ".webp":
            if ffmpeg is None:
                print("ffmpeg is not on PATH; it is needed to convert the WebP review art.")
                return 1
            subprocess.run(
                [ffmpeg, "-loglevel", "error", "-y", "-i", str(source), "-pix_fmt", "rgba", str(out)],
                check=True,
            )
        else:
            shutil.copyfile(source, out)
        manifest[target] = digest(source)
    MANIFEST.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
    print(f"Staged {len(manifest)} files in {TARGET.relative_to(ROOT)}.")
    return 0


if __name__ == "__main__":
    sys.exit(check() if "--check" in sys.argv[1:] else sync())
