"""Package owner-reviewed gear studies as layered source SVGs and create board UI source art.

This script preserves reviewed gear geometry, removes tier text that belongs to runtime UI,
and writes transparent SVG components. It does not export raster runtime textures or approve art.
"""

from __future__ import annotations

import copy
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STUDIES = ROOT / "assets-source" / "gears" / "studies"
MASTERS = ROOT / "assets-source" / "gears" / "masters"
BOARD = ROOT / "assets-source" / "ui" / "board"
MANIFEST = ROOT / "shared" / "art" / "asset_manifest.json"
SVG = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG)

GEARS = {
    "core.wayfarer": "gear_core_wayfarer",
    "drive.coupler": "gear_drive_coupler",
    "boost.ratchet": "gear_boost_ratchet",
    "unit.rivetguard": "gear_unit_rivetguard",
    "turret.spark": "gear_turret_spark",
}
STATES = ["blocked", "conflicted", "dragging", "invalid", "jammed", "merge", "powered", "producing", "selected", "unpowered", "valid"]


def tag(name: str) -> str:
    return f"{{{SVG}}}{name}"


def set_accessibility(root: ET.Element, asset_id: str, title: str, description: str) -> None:
    title_id = f"{asset_id}_title"
    title_node = ET.Element(tag("title"), {"id": title_id})
    title_node.text = title
    desc = ET.Element(tag("desc"))
    desc.text = description
    root.insert(0, desc)
    root.insert(0, title_node)
    root.set("role", "img")
    root.set("aria-labelledby", title_id)
    root.set("data-asset-id", asset_id)


def write_svg(path: Path, root: ET.Element) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    ET.indent(root, space="  ")
    path.write_text(ET.tostring(root, encoding="unicode") + "\n", encoding="utf-8", newline="\n")


def gear_master(key: str, asset_prefix: str, tier: int) -> ET.Element:
    source = STUDIES / f"{key}_t{tier:02}_v001.svg"
    root = ET.parse(source).getroot()
    master_id = f"{asset_prefix}_t{tier:02}_master"
    for layer in root.findall(tag("g")):
        layer_name = layer.get("data-layer")
        if not layer_name:
            continue
        layer.set("id", f"{master_id}_{re.sub(r'[^a-z0-9]+', '_', layer_name)}")
        if layer_name == "tier-marker":
            for text_node in list(layer.findall(tag("text"))):
                layer.remove(text_node)
            layer.set("data-runtime-value-slot", "tier-number")
            layer.set("aria-label", "Tier number is drawn by runtime UI")
    set_accessibility(root, master_id, f"{key} tier {tier} gear master", "Layered gear source. Numeric tier and live state are rendered by the game UI.")
    root.set("data-gear-id", key)
    return root


def overlay_master(state: str) -> ET.Element:
    source = STUDIES / f"overlay_{state}_v001.svg"
    root = ET.parse(source).getroot()
    asset_id = f"gear_overlay_{state}"
    content = list(root)
    group = ET.Element(tag("g"), {"id": f"{asset_id}_state", "data-layer": "state-overlay"})
    for child in content:
        if child.tag not in {tag("title"), tag("desc")}:
            root.remove(child)
            group.append(child)
    root.append(group)
    set_accessibility(root, asset_id, f"Gear state overlay: {state}", "Transparent state treatment to be composited over the gear master by runtime UI.")
    return root


def board_svg(asset_id: str, title: str, desc: str, body: str, viewbox: str = "0 0 256 256") -> ET.Element:
    root = ET.Element(tag("svg"), {"viewBox": viewbox, "version": "1.1"})
    set_accessibility(root, asset_id, title, desc)
    group = ET.SubElement(root, tag("g"), {"id": f"{asset_id}_art", "data-layer": "illustration"})
    group.append(ET.fromstring(f'<g xmlns="{SVG}">{body}</g>'))
    return root


def build_board_art() -> None:
    assets = {
        "ui_board_cell_base": ("Recessed board cell", "Reusable empty cell with an industrial metal rim and dark inset.", '<rect x="14" y="20" width="228" height="216" rx="28" fill="#111820" stroke="#090D12" stroke-width="8"/><rect x="24" y="28" width="208" height="196" rx="22" fill="#252D36" stroke="#4E7896" stroke-width="5"/><path d="M42 47h40M174 47h40M42 205h40M174 205h40" stroke="#6FA9B6" stroke-width="3" opacity=".75"/><g fill="#F2E6D1"><circle cx="40" cy="45" r="4"/><circle cx="216" cy="45" r="4"/><circle cx="40" cy="211" r="4"/><circle cx="216" cy="211" r="4"/></g>'),
        "ui_board_selection_highlight": ("Selected cell highlight", "Teal corner brackets mark a selected cell without obscuring its gear.", '<path d="M42 76V48q0-9 9-9h28M177 39h28q9 0 9 9v28M214 180v28q0 9-9 9h-28M79 217H51q-9 0-9-9v-28" fill="none" stroke="#A4D75B" stroke-width="9" stroke-linecap="round"/><circle cx="128" cy="128" r="7" fill="#F4BF4F"/>'),
        "ui_board_port_indicator": ("Gear port indicator", "Four directional socket lamps show orthogonal connection ports.", '<g fill="#6FA9B6" stroke="#111820" stroke-width="5"><rect x="111" y="20" width="34" height="55" rx="14"/><rect x="111" y="181" width="34" height="55" rx="14"/><rect x="20" y="111" width="55" height="34" rx="14"/><rect x="181" y="111" width="55" height="34" rx="14"/></g><g fill="#FFF3C4"><circle cx="128" cy="41" r="5"/><circle cx="128" cy="215" r="5"/><circle cx="41" cy="128" r="5"/><circle cx="215" cy="128" r="5"/></g>'),
        "ui_board_drag_preview": ("Gear placement ghost", "Translucent teal placement frame with a clear central asset window.", '<rect x="26" y="26" width="204" height="204" rx="26" fill="#4FA39A" fill-opacity=".16" stroke="#6FA9B6" stroke-width="5" stroke-dasharray="12 7"/><path d="M128 58v140M58 128h140" stroke="#FFF3C4" stroke-width="3" stroke-opacity=".62"/><circle cx="128" cy="128" r="47" fill="#252D36" fill-opacity=".42" stroke="#A4D75B" stroke-width="4"/>'),
        "ui_board_purchase_card": ("Gear shop offer card", "Layered metal card with blank name, art and price slots for localized UI text.", '<path d="M32 13h192l18 20v190l-18 20H32l-18-20V33z" fill="#252D36" stroke="#111820" stroke-width="10"/><path d="M35 25h186l9 10v35H26V35z" fill="#3F4B57" stroke="#6FA9B6" stroke-width="4"/><rect x="43" y="85" width="170" height="103" rx="18" fill="#171D24" stroke="#4E7896" stroke-width="5"/><path d="M51 206h154" stroke="#6FA9B6" stroke-width="5"/><rect x="146" y="192" width="70" height="42" rx="12" fill="#C99A4E" stroke="#111820" stroke-width="5"/><circle cx="59" cy="213" r="10" fill="#F4BF4F" stroke="#111820" stroke-width="4"/><circle cx="219" cy="50" r="4" fill="#F2E6D1"/>'),
        "ui_board_cost_badge": ("Scrap cost badge", "Warm brass-edged badge with a bolt token well and blank value slot.", '<path d="M32 12h190l22 22v52l-22 22H32L10 86V34z" fill="#3F4B57" stroke="#111820" stroke-width="8"/><path d="M39 20h176l16 16v48l-16 16H39L23 84V36z" fill="#C99A4E" stroke="#F4BF4F" stroke-width="4"/><circle cx="55" cy="60" r="23" fill="#171D24" stroke="#F2E6D1" stroke-width="4"/><path d="M55 43v34m-12-17h24" stroke="#F4BF4F" stroke-width="5" stroke-linecap="round"/>', "0 0 256 120"),
        "ui_board_reroll_button": ("Offer reroll control", "Compact riveted metal button with a brass circular-arrows symbol; label stays code-rendered.", '<path d="M38 12h180l24 24v72l-24 24H38l-24-24V36z" fill="#252D36" stroke="#111820" stroke-width="8"/><path d="M48 24h160l16 16v64l-16 16H48l-16-16V40z" fill="#3F4B57" stroke="#6FA9B6" stroke-width="4"/><path d="M97 57a29 29 0 0 1 49-15l8-8 4 28-28-3 8-8a18 18 0 0 0-30 10m15 22a29 29 0 0 1-49 15l-8 8-4-28 28 3-8 8a18 18 0 0 0 30-10" fill="#F4BF4F" stroke="#111820" stroke-width="4" stroke-linejoin="round"/>', "0 0 256 144"),
        "ui_board_sell_area": ("Gear sale drop zone", "Industrial tray with a clear scrap symbol and dashed safe drop boundary.", '<path d="M22 47h212v153l-22 26H44l-22-26z" fill="#252D36" stroke="#111820" stroke-width="9"/><path d="M32 58h192v134l-18 20H50l-18-20z" fill="none" stroke="#D65760" stroke-width="5" stroke-dasharray="12 8"/><path d="M86 89h84l-7 75H93z" fill="#3F4B57" stroke="#F2E6D1" stroke-width="5"/><path d="M77 80h102m-72-12h42" stroke="#F2E6D1" stroke-width="6" stroke-linecap="round"/><path d="M104 104v40m24-40v40m24-40v40" stroke="#D65760" stroke-width="7" stroke-linecap="round"/>'),
        "ui_board_undo_control": ("Undo control", "Small dark-metal button with an amber return arrow; label remains code-rendered.", '<path d="M46 12h164q34 0 34 34v164q0 34-34 34H46q-34 0-34-34V46q0-34 34-34" fill="#252D36" stroke="#111820" stroke-width="9"/><rect x="31" y="29" width="194" height="194" rx="30" fill="#3F4B57" stroke="#6FA9B6" stroke-width="4"/><path d="M84 102h62a39 39 0 1 1-36 54" fill="none" stroke="#F4BF4F" stroke-width="13" stroke-linecap="round"/><path d="M81 70 53 104l43 10" fill="#F4BF4F" stroke="#111820" stroke-width="5" stroke-linejoin="round"/>'),
    }
    for asset_id, (title, description, body, *viewbox) in assets.items():
        root = board_svg(asset_id, title, description, body, viewbox[0] if viewbox else "0 0 256 256")
        write_svg(BOARD / f"{asset_id}_v001.svg", root)


def write_review_page() -> None:
    gear_cards = []
    for key, prefix in GEARS.items():
        for tier in (1, 2, 3):
            src = f"masters/{prefix}_t{tier:02}_master_v001.svg"
            gear_cards.append(f'<article><img src="{src}" alt="{key} tier {tier}"><h3>{key} · T{tier}</h3><code>{src}</code></article>')
    overlay_cards = []
    for state in STATES:
        src = f"masters/overlays/gear_overlay_{state}_v001.svg"
        overlay_cards.append(f'<article><img src="{src}" alt="{state} state overlay"><h3>{state}</h3><code>{src}</code></article>')
    layer_cards = []
    for path in sorted((MASTERS / "layers").glob("*.svg")):
        rel = path.relative_to(ROOT / "assets-source" / "gears").as_posix()
        layer_cards.append(f'<article><img src="{rel}" alt="{path.stem}"><code>{path.stem}</code></article>')
    board_cards = []
    for path in sorted(BOARD.glob("*.svg")):
        rel = Path("..") / "ui" / "board" / path.name
        board_cards.append(f'<article><img src="{rel.as_posix()}" alt="{path.stem}"><code>{path.stem}</code></article>')
    html = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GEARBOUND · Phase 05.2 source pack review</title>
<style>
:root{color-scheme:dark;background:#171d24;color:#f2e6d1;font:16px 'Segoe UI',Arial,sans-serif}*{box-sizing:border-box}body{margin:0}main{max-width:1440px;margin:auto;padding:24px}h1{color:#f4bf4f}h2{margin-top:42px;border-bottom:1px solid #4e7896;padding-bottom:8px}.notice{padding:14px 18px;border-left:4px solid #f4bf4f;background:#332d24;line-height:1.5}.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(180px,1fr));gap:12px}.grid article{padding:12px;border:1px solid #3f4b57;border-radius:12px;background:#252d36;overflow:hidden}.gear{grid-template-columns:repeat(auto-fill,minmax(230px,1fr))}.gear img{width:100%;height:210px;object-fit:contain;background:#111820;border-radius:8px}.overlay img{width:100%;height:112px;object-fit:contain;background:radial-gradient(circle,#3f4b57,#111820);border-radius:8px}.board img{width:100%;height:150px;object-fit:contain;background:#111820;border-radius:8px}.layers img{width:100%;height:92px;object-fit:contain;background:#111820;border-radius:8px}h3{margin:8px 0 4px;font-size:.96rem}code{font-size:.72rem;color:#9fb0b4;overflow-wrap:anywhere}footer{margin:36px 0;color:#9fb0b4}
</style></head><body><main>
<p>GEARBOUND · PHASE 05.2 · EDITABLE VECTOR SOURCE REVIEW</p><h1>Starter gear and board art source pack</h1>
<p class="notice"><strong>REVIEW SOURCE · NOT PRODUCTION APPROVED.</strong> Gear geometry follows the owner's approved concept package. Master layers and board components are source art only; pivots, scale, Unreal integration and gameplay readability remain open. Tier labels, prices and state data stay code-rendered.</p>
<h2>15 gear masters</h2><div class="grid gear">""" + "".join(gear_cards) + """</div>
<h2>11 state overlays</h2><div class="grid overlay">""" + "".join(overlay_cards) + """</div>
<h2>120 isolated gear layers</h2><div class="grid layers">""" + "".join(layer_cards) + """</div>
<h2>9 board components</h2><div class="grid board">""" + "".join(board_cards) + """</div>
<footer>Source generator: tools/art/build_phase05_gear_sources.py. These vectors are authored/packaged source files, not Unreal asset validation or device evidence.</footer>
</main></body></html>
"""
    review = ROOT / "assets-source" / "gears" / "gear_source_pack_review_v001.html"
    review.write_text(html, encoding="utf-8", newline="\n")


def manifest_record(asset_id: str, source_path: str) -> dict:
    return {
        "assetId": asset_id,
        "category": "ui",
        "logicalOwnerId": "board",
        "sourcePath": source_path,
        "runtimePaths": [],
        "sourceWidth": 256,
        "sourceHeight": 256,
        "runtimeWidth": None,
        "runtimeHeight": None,
        "pivotX": None,
        "pivotY": None,
        "trimOffset": None,
        "originalCanvasSize": [256, 256],
        "atlasGroup": "atlas_board",
        "colorSpace": "sRGB",
        "animationReference": None,
        "drawOrder": None,
        "license": "Original project vector artwork authored for GEARBOUND; no proprietary reference assets used.",
        "provenance": "Hand-authored SVG source, 2026-12-03; generated by tools/art/build_phase05_gear_sources.py",
        "revision": 1,
        "status": "concept",
        "reviewer": None,
        "acceptanceEvidence": [],
        "priority": "P0",
        "notes": "Editable board UI component source. Dynamic labels and values remain code-rendered; technical, gameplay-scale and Unreal validation are open.",
    }


def component_manifest_record(asset_id: str, source_path: str, owner_id: str) -> dict:
    return {
        "assetId": asset_id,
        "category": "gear_component",
        "logicalOwnerId": owner_id,
        "sourcePath": source_path,
        "runtimePaths": [],
        "sourceWidth": 200,
        "sourceHeight": 200,
        "runtimeWidth": None,
        "runtimeHeight": None,
        "pivotX": None,
        "pivotY": None,
        "trimOffset": None,
        "originalCanvasSize": [200, 200],
        "atlasGroup": "atlas_gears",
        "colorSpace": "sRGB",
        "animationReference": None,
        "drawOrder": None,
        "license": "Original project vector artwork; extracted as an editable layer from an owner-reviewed GEARBOUND concept master.",
        "provenance": "Layer export from assets-source/gears/masters; tools/art/build_phase05_gear_sources.py, 2026-12-03.",
        "revision": 1,
        "status": "concept",
        "reviewer": None,
        "acceptanceEvidence": [],
        "priority": "P0",
        "notes": "Isolated transparent layer export. Pivot, trim, standalone read, center registration and Unreal validation remain open; not production-approved.",
    }


def build() -> None:
    master_records: dict[str, str] = {}
    component_records: dict[str, str] = {}
    for key, prefix in GEARS.items():
        for tier in (1, 2, 3):
            root = gear_master(key, prefix, tier)
            asset_id = f"review_{key.replace('.', '_')}_t{tier:02}"
            relative = f"assets-source/gears/masters/{prefix}_t{tier:02}_master_v001.svg"
            write_svg(ROOT / relative, root)
            master_records[asset_id] = relative
            for layer in root.findall(tag("g")):
                layer_name = layer.get("data-layer")
                if not layer_name:
                    continue
                layer_root = ET.Element(tag("svg"), {"viewBox": root.get("viewBox", "0 0 200 200"), "version": "1.1"})
                layer_id = f"{prefix}_t{tier:02}_{re.sub(r'[^a-z0-9]+', '_', layer_name)}"
                set_accessibility(layer_root, layer_id, f"{key} tier {tier} {layer_name}", "Transparent isolated layer exported from the owner-approved gear master study.")
                layer_root.set("data-gear-id", key)
                layer_root.append(copy.deepcopy(layer))
                layer_relative = f"assets-source/gears/masters/layers/{layer_id}_v001.svg"
                write_svg(ROOT / layer_relative, layer_root)
                component_records[layer_id] = layer_relative
    overlay_records: dict[str, str] = {}
    for state in STATES:
        root = overlay_master(state)
        relative = f"assets-source/gears/masters/overlays/gear_overlay_{state}_v001.svg"
        write_svg(ROOT / relative, root)
        overlay_records[f"review_overlay_{state}"] = relative

    build_board_art()
    write_review_page()
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    by_id = {entry["assetId"]: entry for entry in manifest["assets"]}
    for records in (master_records, overlay_records):
        for asset_id, relative in records.items():
            entry = by_id[asset_id]
            if entry["sourcePath"] != relative:
                entry["revision"] += 1
            entry["sourcePath"] = relative
            entry["provenance"] = f"Layer-packaged from owner-reviewed approved-concept vector study; tools/art/build_phase05_gear_sources.py, 2026-12-03."
            entry["notes"] = "Owner-approved gear geometry packaged as an editable SVG master with explicit layer IDs; code-rendered tier text is removed. Remains approved_concept, not production-approved or runtime-integrated."
    for asset_id, relative in component_records.items():
        owner_id = next(key for key, prefix in GEARS.items() if asset_id.startswith(prefix + "_"))
        if asset_id in by_id:
            entry = by_id[asset_id]
            if entry["sourcePath"] != relative:
                entry["revision"] += 1
            entry["sourcePath"] = relative
        else:
            entry = component_manifest_record(asset_id, relative, owner_id)
            manifest["assets"].append(entry)
            by_id[asset_id] = entry
    for asset_id in ["ui_board_cell_base", "ui_board_selection_highlight", "ui_board_port_indicator", "ui_board_drag_preview", "ui_board_purchase_card", "ui_board_cost_badge", "ui_board_reroll_button", "ui_board_sell_area", "ui_board_undo_control"]:
        relative = f"assets-source/ui/board/{asset_id}_v001.svg"
        if asset_id in by_id:
            entry = by_id[asset_id]
            if entry["sourcePath"] != relative:
                entry["revision"] += 1
            entry["sourcePath"] = relative
            entry["sourceWidth"], entry["sourceHeight"] = (256, 120) if asset_id == "ui_board_cost_badge" else (256, 256)
            entry["originalCanvasSize"] = [entry["sourceWidth"], entry["sourceHeight"]]
            entry["license"] = "Original project vector artwork authored for GEARBOUND; no proprietary reference assets used."
            entry["provenance"] = "Hand-authored SVG source, 2026-12-03; tools/art/build_phase05_gear_sources.py"
            entry["status"] = "concept"
            entry["notes"] = "Editable board UI component source. Dynamic labels and values remain code-rendered; technical, gameplay-scale and Unreal validation are open."
        else:
            manifest["assets"].append(manifest_record(asset_id, relative))
    MANIFEST.write_text(json.dumps(manifest, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"Wrote {len(master_records)} layered gear masters, {len(component_records)} isolated gear layers, {len(overlay_records)} overlays, 9 board components and updated {len(master_records) + len(overlay_records)} reviewed manifest records.")


if __name__ == "__main__":
    if "--check" in sys.argv[1:]:
        missing = [str(path.relative_to(ROOT)) for path in [MASTERS, BOARD] if not path.exists()]
        if missing:
            print("Missing generated directories: " + ", ".join(missing))
            raise SystemExit(1)
        print("Generated source directories exist; rerun without --check to refresh them.")
    else:
        build()
