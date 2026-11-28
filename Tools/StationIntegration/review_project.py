"""Check exported UE registry dependencies and write the current audit report."""

import argparse
import csv
import json
from collections import Counter
from pathlib import Path


ROOTS = (
    "/Game/UI/MainMenuMap",
    "/Game/StationIntegration/StationIntegrationMap",
    "/Game/RoomIntegration/RoomIntegrationMap",
    "/Game/UI/BP_MenuGameInstance",
    "/Game/Interaction/BP_StationGameMode",
    # WinterGeometry.LargerDish uses this retained source mesh in the editor.
    "/Game/RoomArt/DishLatest/SM_DishLatestClean",
)


def review(folder, output):
    with (folder / "assets.tsv").open(encoding="utf-8-sig") as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    assets = {row["package"]: row for row in rows}
    visited = set()
    pending = list(ROOTS)
    while pending:
        package = pending.pop()
        if package in visited:
            continue
        visited.add(package)
        if package in assets:
            pending.extend(filter(None, assets[package]["dependencies"].split("|")))
    unreachable = sorted(set(assets) - visited)
    missing = sorted(visited - set(assets))
    graphs = (folder / "blueprints.tsv").read_text(encoding="utf-8-sig").splitlines()
    report = {
        "base_commit": "9a1588de7895f581d4087fc87c2f8da35648cbf2",
        "engine": "5.0.3",
        "roots": list(ROOTS),
        "assets": len(assets),
        "graphs": len(graphs),
        "blueprints": len({row.split("\t")[0] for row in graphs}),
        "classes": dict(sorted(Counter(row["class"] for row in rows).items())),
        "reachable": len(set(assets) & visited),
        "unreachable": unreachable,
        "missing_game_dependencies": missing,
    }
    output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, ensure_ascii=False, indent=2))
    if missing:
        raise SystemExit("Missing referenced packages")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    review(options.folder, options.output)
