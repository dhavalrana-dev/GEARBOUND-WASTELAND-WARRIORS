"""Build an offline visual audit of Rivet's concept rig atlases and P0 pose guides.

This page is a source-art review aid. It does not validate pivots, approve assets, or
replace the Unreal articulated preview required by Phase 05.1.
"""

from __future__ import annotations

import html
import json
import os
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "assets-source" / "characters" / "rivet" / "rig_fit_review_v001.html"
RIGS = ROOT / "shared" / "art" / "character_rigs.json"
ANIMATIONS = ROOT / "shared" / "art" / "animation_catalog.json"
MANIFEST = ROOT / "shared" / "art" / "asset_manifest.json"


def png_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Not a PNG: {path.relative_to(ROOT)}")
    return struct.unpack(">II", data[16:24])


def rel(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def validate_contract(rigs: list[dict], animations: dict, assets: dict[str, dict]) -> None:
    rig_by_id = {rig["rigId"]: rig for rig in rigs}
    if len(rig_by_id) != len(rigs):
        raise ValueError("Rig IDs must be unique")
    pose_library = animations["poseLibrary"]
    pose_by_id = {pose["poseId"]: pose for pose in pose_library}
    if len(pose_by_id) != len(pose_library):
        raise ValueError("Pose IDs must be unique")

    for rig in rigs:
        bones = {bone["id"]: bone for bone in rig["skeleton"]}
        if len(bones) != len(rig["skeleton"]):
            raise ValueError(f"Bone IDs must be unique in {rig['rigId']}")
        roots = [bone for bone in bones.values() if bone["parent"] is None]
        if len(roots) != 1:
            raise ValueError(f"{rig['rigId']} must have exactly one root bone")
        for bone in bones.values():
            parent = bone["parent"]
            if parent is not None and parent not in bones:
                raise ValueError(f"Unknown parent bone {parent} in {rig['rigId']}")
            seen: set[str] = set()
            current = bone
            while current["parent"] is not None:
                if current["id"] in seen:
                    raise ValueError(f"Bone hierarchy cycle at {current['id']}")
                seen.add(current["id"])
                current = bones[current["parent"]]
        part_ids = [part["assetId"] for part in rig["parts"]]
        if len(set(part_ids)) != len(part_ids):
            raise ValueError(f"Part IDs must be unique in {rig['rigId']}")
        for part in rig["parts"]:
            if part["bone"] not in bones:
                raise ValueError(f"Part {part['assetId']} references unknown bone {part['bone']}")
            if part["assetId"] not in assets:
                raise ValueError(f"Part is missing its manifest record: {part['assetId']}")

    for pose in pose_library:
        for transform in pose["transforms"]:
            matching_rigs = [rig for rig in rigs if transform["bone"] in {bone["id"] for bone in rig["skeleton"]}]
            if not matching_rigs:
                raise ValueError(f"Pose {pose['poseId']} references unknown bone {transform['bone']}")
            for rig in matching_rigs:
                bone = next(bone for bone in rig["skeleton"] if bone["id"] == transform["bone"])
                low, high = bone["limitsDeg"]
                if not low <= transform["rotationDeg"] <= high:
                    raise ValueError(f"Pose {pose['poseId']} rotates {transform['bone']} outside {low}..{high} degrees")

    for clip in animations["clips"]:
        rig = rig_by_id.get(clip["rigId"])
        if rig is None or rig["characterId"] != clip["characterId"]:
            raise ValueError(f"Clip {clip['clipId']} references an unknown or mismatched rig")
        ticks = [key["tick"] for key in clip["poseKeys"]]
        if ticks != sorted(set(ticks)) or not ticks or ticks[0] != 0 or ticks[-1] > clip["durationTicks"]:
            raise ValueError(f"Clip {clip['clipId']} has invalid pose-key ticks")
        for key in clip["poseKeys"]:
            if key["pose"] not in pose_by_id:
                raise ValueError(f"Clip {clip['clipId']} references unknown pose {key['pose']}")
        for marker in clip["markers"]:
            if marker["tick"] > clip["durationTicks"]:
                raise ValueError(f"Marker {marker['name']} exceeds clip {clip['clipId']}")


def render() -> str:
    rigs = json.loads(RIGS.read_text(encoding="utf-8"))["rigs"]
    animations = json.loads(ANIMATIONS.read_text(encoding="utf-8"))
    assets = {item["assetId"]: item for item in json.loads(MANIFEST.read_text(encoding="utf-8"))["assets"]}
    validate_contract(rigs, animations, assets)
    page_dir = OUTPUT.parent
    sections: list[str] = []
    part_count = 0
    missing_pivots = 0
    unfitted = 0

    for rig in rigs:
        parts = rig["parts"]
        part_count += len(parts)
        missing_pivots += sum(part["pivot"] is None for part in parts)
        unfitted += sum(part["fitStatus"] != "fitted" for part in parts)
        rows: list[str] = []
        atlas_cells: dict[str, list[dict]] = {}
        for part in parts:
            atlas_id = part["atlasAssetId"] or part["assetId"]
            asset = assets.get(atlas_id)
            if asset is None:
                raise ValueError(f"Missing manifest asset: {atlas_id}")
            image_path = ROOT / asset["sourcePath"]
            if not image_path.exists():
                raise ValueError(f"Missing source image: {asset['sourcePath']}")
            cols, rws = part["atlasGrid"] or [1, 1]
            x, y = part["cell"] or [0, 0]
            if not (0 <= x < cols and 0 <= y < rws):
                raise ValueError(f"Atlas cell outside grid: {part['assetId']}")
            width, height = png_size(image_path)
            ratio = (width / cols) / (height / rws)
            bg_size = f"{cols * 100}% {rws * 100}%"
            bg_pos = f"{0 if cols == 1 else x * 100 / (cols - 1):g}% {0 if rws == 1 else y * 100 / (rws - 1):g}%"
            image_rel = Path(os.path.relpath(image_path, page_dir)).as_posix()
            crop = (
                f'<div class="crop" style="aspect-ratio:{ratio:.5f};background-image:url(\'{html.escape(image_rel, quote=True)}\');'
                f'background-size:{bg_size};background-position:{bg_pos}"></div>'
            )
            pivot = "unset" if part["pivot"] is None else f"{part['pivot'][0]:.3f}, {part['pivot'][1]:.3f}"
            rows.append(
                "<article class='part'>"
                f"{crop}<div class='part-meta'><strong>{html.escape(part['assetId'])}</strong>"
                f"<span>bone: {html.escape(part['bone'])}</span>"
                f"<span>atlas cell: {x}, {y} / {cols}×{rws}</span>"
                f"<span>draw order: {part['drawOrder']} · pivot: {pivot}</span>"
                f"<span class='status'>{html.escape(part['fitStatus'])}</span></div></article>"
            )
            if part["atlasAssetId"]:
                atlas_cells.setdefault(atlas_id, []).append(part)

        atlas_sections: list[str] = []
        for atlas_id, atlas_parts in atlas_cells.items():
            asset = assets[atlas_id]
            image_path = ROOT / asset["sourcePath"]
            image_rel = Path(__import__("os").path.relpath(image_path, page_dir)).as_posix()
            grids = {tuple(p["atlasGrid"]) for p in atlas_parts}
            if len(grids) != 1:
                raise ValueError(f"Conflicting grids for atlas {atlas_id}")
            cols, rws = next(iter(grids))
            width, height = png_size(image_path)
            labels = []
            for part in atlas_parts:
                x, y = part["cell"]
                left = x * 100 / cols
                top = y * 100 / rws
                labels.append(f"<span style='left:{left:.3f}%;top:{top:.3f}%;width:{100 / cols:.3f}%'>{html.escape(part['assetId'])}</span>")
            atlas_sections.append(
                f"<section class='atlas'><h3>{html.escape(atlas_id)} <small>{width} × {height} · {cols} × {rws}</small></h3>"
                f"<div class='atlas-image' style='aspect-ratio:{width}/{height};background-image:url(\'{html.escape(image_rel, quote=True)}\')'>"
                f"<div class='grid' style='--cell-w:{100 / cols:.5f}%;--cell-h:{100 / rws:.5f}%'></div>{''.join(labels)}</div></section>"
            )

        sections.append(
            f"<section class='rig'><h2>{html.escape(rig['rigId'])} <small>{html.escape(rig['status'])}</small></h2>"
            f"<p>{len(rig['skeleton'])} bones · {len(parts)} registered source parts</p>"
            f"<div class='atlas-grid'>{''.join(atlas_sections)}</div><div class='parts-grid'>{''.join(rows)}</div></section>"
        )

    poses = animations["poseLibrary"]
    clips = animations["clips"]
    pose_map = {pose["poseId"]: pose for pose in poses}
    clip_rows = []
    for clip in clips:
        keys = " → ".join(f"{key['tick']}: {key['pose']}" for key in clip["poseKeys"])
        clip_rows.append(
            f"<tr><td>{html.escape(clip['clipId'])}</td><td>{clip['durationTicks']} ticks</td>"
            f"<td>{'loop' if clip['loop'] else 'once'}</td><td>{html.escape(clip['trigger'])}</td><td>{html.escape(keys)}</td></tr>"
        )
    pose_rows = []
    for pose in poses:
        bones = ", ".join(t["bone"] for t in pose["transforms"])
        pose_rows.append(f"<li><strong>{html.escape(pose['poseId'])}</strong><span>{html.escape(bones or 'rest pose')}</span></li>")
    unknown_poses = sorted({key["pose"] for clip in clips for key in clip["poseKeys"]} - set(pose_map))
    if unknown_poses:
        raise ValueError(f"Clips reference missing poses: {unknown_poses}")

    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rivet rig fit review v001</title><style>
:root{{--paper:#181a1c;--panel:#232629;--line:#454b4f;--ink:#f2e8d8;--muted:#b7afa3;--copper:#dc8d54;--teal:#4e8e8a}}
*{{box-sizing:border-box}}body{{margin:0;background:var(--paper);color:var(--ink);font:15px/1.45 Segoe UI,Arial,sans-serif}}
main{{max-width:1440px;margin:auto;padding:28px}}header{{border-bottom:1px solid var(--line);padding-bottom:20px;margin-bottom:24px}}
h1,h2,h3,p{{margin-top:0}}h1{{font-size:clamp(27px,4vw,44px);margin-bottom:8px}}h2{{margin:0 0 8px}}h3{{font-size:16px;margin:0 0 10px}}
small,.muted{{color:var(--muted);font-weight:400}}.pill{{display:inline-block;border:1px solid var(--copper);color:var(--copper);border-radius:99px;padding:3px 10px;font-size:12px;text-transform:uppercase;letter-spacing:.08em}}
.warning{{background:#3b2c22;border-left:4px solid var(--copper);padding:14px 16px;margin:18px 0}}.summary{{display:flex;gap:10px;flex-wrap:wrap;margin:16px 0}}.summary span{{padding:8px 12px;background:var(--panel);border:1px solid var(--line);border-radius:8px}}
.rig{{margin:28px 0;padding:20px;background:var(--panel);border:1px solid var(--line);border-radius:12px}}.atlas-grid,.parts-grid{{display:grid;grid-template-columns:repeat(auto-fit,minmax(230px,1fr));gap:14px;margin:18px 0}}
.atlas,.part{{padding:12px;border:1px solid var(--line);border-radius:8px;background:#1c1e20}}.atlas-image{{position:relative;width:100%;background-size:100% 100%;background-repeat:no-repeat}}
.grid{{position:absolute;inset:0;background-image:linear-gradient(to right,transparent calc(100% - 1px),#fff8 calc(100% - 1px)),linear-gradient(to bottom,transparent calc(100% - 1px),#fff8 calc(100% - 1px));background-size:var(--cell-w) 100%,100% var(--cell-h);pointer-events:none}}
.atlas-image>span{{position:absolute;padding:3px 5px;background:#111d;color:#fff;font-size:9px;overflow-wrap:anywhere;transform:translate(0,0)}}.crop{{width:100%;background-repeat:no-repeat;background-color:#111;image-rendering:auto;border-radius:4px}}
.part-meta{{display:grid;gap:3px;margin-top:8px;font-size:12px}}.part-meta strong{{font-size:13px;overflow-wrap:anywhere}}.status{{color:var(--copper);text-transform:uppercase;letter-spacing:.06em}}
table{{width:100%;border-collapse:collapse;font-size:13px}}th,td{{padding:9px;text-align:left;vertical-align:top;border-bottom:1px solid var(--line)}}th{{color:var(--copper)}}.poses{{columns:2;column-gap:28px;padding-left:22px}}.poses li{{break-inside:avoid;margin:0 0 9px}}.poses span{{display:block;color:var(--muted);font-size:12px}}
footer{{margin-top:28px;border-top:1px solid var(--line);padding-top:14px;color:var(--muted);font-size:12px}}
@media(max-width:700px){{main{{padding:16px}}.poses{{columns:1}}table{{display:block;overflow:auto}}}}
</style></head><body><main>
<header><span class="pill">Source review · concept</span><h1>Rivet rig fit review</h1><p class="muted">Tactile Industrial Comic 2.5D · right-facing side view · generated from the shared rig and animation metadata</p>
<div class="warning"><strong>Not production-approved.</strong> Atlas cells are shown exactly as registered. Pivots, part fit, transform curves, layered Unreal playback, and event synchronization still require review. This page does not change manifest approval states.</div>
<div class="summary"><span>{part_count} source parts</span><span>{missing_pivots} pivots unset</span><span>{unfitted} parts not fitted</span><span>{len(clips)} P0 clips</span></div></header>
{''.join(sections)}
<section class="rig"><h2>P0 clip timing</h2><table><thead><tr><th>Clip</th><th>Length</th><th>Mode</th><th>Trigger</th><th>Pose keys (30 Hz)</th></tr></thead><tbody>{''.join(clip_rows)}</tbody></table>
<h2 style="margin-top:24px">Pose guide coverage</h2><ul class="poses">{''.join(pose_rows)}</ul></section>
<footer>Source: shared/art/character_rigs.json and shared/art/animation_catalog.json. Source images remain under assets-source/characters/rivet/layered/.</footer>
</main></body></html>"""


def main() -> int:
    expected = render()
    if "--check" in sys.argv[1:]:
        if not OUTPUT.exists() or OUTPUT.read_text(encoding="utf-8") != expected:
            print(f"stale: {rel(OUTPUT)}")
            return 1
        print(f"Rivet rig review is current ({rel(OUTPUT)}).")
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(expected, encoding="utf-8", newline="\n")
    print(f"Wrote {rel(OUTPUT)}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
