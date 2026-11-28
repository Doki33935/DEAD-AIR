"""Package an Unreal Blueprint project for review with only project files."""

import argparse
import zipfile
from pathlib import Path


def package(project, destination):
    project = project.resolve()
    descriptors = list(project.glob("*.uproject"))
    if len(descriptors) != 1:
        raise ValueError("Expected exactly one .uproject descriptor")
    files = descriptors + sorted((project / "Config").rglob("*.ini"))
    files += sorted(path for path in (project / "Content").rglob("*") if path.is_file())
    if not (project / "Content/UI/MainMenuMap.umap").is_file():
        raise ValueError("The menu map is missing")
    for path in files:
        with path.open("rb") as stream:
            if stream.read(80).startswith(b"version https://git-lfs.github.com/spec/v1"):
                raise ValueError(f"Unresolved Git LFS file: {path}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(destination, "x", zipfile.ZIP_DEFLATED, compresslevel=1) as archive:
        for path in files:
            archive.write(path, "DEAD_AIR/" + path.relative_to(project).as_posix())
    with zipfile.ZipFile(destination) as archive:
        if len(archive.infolist()) != len(files) or archive.testzip():
            raise ValueError("Archive verification failed")
    print(f"Verified {len(files)} project files, {destination.stat().st_size} bytes")
    print(destination.resolve())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("destination", type=Path)
    options = parser.parse_args()
    package(options.project, options.destination)
