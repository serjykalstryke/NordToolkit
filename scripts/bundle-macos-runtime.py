#!/usr/bin/env python3
"""Bundle the linked macOS runtime dependency closure."""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess

from pathlib import Path


def run(*args):
    return subprocess.check_output(
        [str(arg) for arg in args],
        text=True,
        stderr=subprocess.STDOUT,
    ).strip()


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def within(path, root):
    return path == root or root in path.parents


def system_library(name):
    return name.startswith((
        "/usr/lib/",
        "/System/Library/",
    ))


def dylib_id(path):
    if path.suffix != ".dylib":
        return None

    lines = run("otool", "-D", path).splitlines()
    return lines[-1].strip() if len(lines) > 1 else None


def dependencies(path):
    identity = dylib_id(path)
    result = []

    for line in run("otool", "-L", path).splitlines():
        if " (compatibility version " not in line:
            continue

        name = line.strip().split(
            " (compatibility version ", 1
        )[0]

        if name != identity:
            result.append(name)

    return result


def rpaths(path):
    return re.findall(
        r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset \d+\)",
        run("otool", "-l", path),
    )


def expand_path(name, origin, executable):
    if name == "@loader_path":
        return origin.parent

    if name == "@executable_path":
        return executable.parent

    if name.startswith("@loader_path/"):
        return origin.parent / name[len("@loader_path/"):]

    if name.startswith("@executable_path/"):
        return executable.parent / name[len("@executable_path/"):]

    if name.startswith("/"):
        return Path(name)

    raise RuntimeError(f"Unsupported path: {name}")


def resolve_dependency(name, origin, executable, library_dir, paths):
    if name.startswith("@rpath/"):
        suffix = name[len("@rpath/"):]

        candidates = [
            expand_path(path, origin, executable) / suffix
            for path in paths
        ]

        candidates.append(library_dir / suffix)

    else:
        candidates = [
            expand_path(name, origin, executable)
        ]

    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve(strict=True)

    raise RuntimeError(
        f"Cannot resolve {name} required by {origin}"
    )


def main():
    parser = argparse.ArgumentParser()

    parser.add_argument("--sdk", required=True, type=Path)
    parser.add_argument("--arch", required=True)
    parser.add_argument("--cellar", required=True, type=Path)

    parser.add_argument("--extra-cellar", type=Path)

    args = parser.parse_args()

    sdk = args.sdk.resolve(strict=True)
    cellar = args.cellar.resolve(strict=True)

    cellars = [cellar]

    if args.extra_cellar:
        cellars.append(
            args.extra_cellar.resolve(strict=True)
        )

    license_sources = {}

    def dependency_cellar(path):
        return next(
            (root for root in cellars if within(path, root)),
            None,
        )


    library_dir = sdk / "lib"
    executable = sdk / "bin/nord-gallery-macos"

    assert executable.is_file()

    # Map original binaries to their bundled counterparts.
    sources = {}
    queue = []
    changes = {}
    provenance = []

    def verify_architecture(path):
        architectures = run("lipo", "-archs", path).split()

        if args.arch not in architectures:
            raise RuntimeError(
                f"{path}: expected {args.arch}, found {architectures}"
            )

        return architectures

    def register(source, destination):
        source = source.resolve(strict=True)

        if source in sources:
            return sources[source]

        architectures = verify_architecture(source)

        if source != destination:
            if destination.exists() or destination.is_symlink():
                raise RuntimeError(
                    f"Library name collision: {destination}"
                )

            if architectures == [args.arch]:
                shutil.copy2(source, destination)
            else:
                run(
                    "lipo", source,
                    "-thin", args.arch,
                    "-output", destination,
                )

            destination.chmod(0o755)

            relative = source.relative_to(
                dependency_cellar(source)
            )
            formula, version = relative.parts[:2]

            if formula in {"x265", "x264"}:
                raise RuntimeError(
                    f"Unexpected GPL encoder: {source}"
                )

            license_sources[(formula, version)] = (
                dependency_cellar(source) / formula / version
            )


            provenance.append({
                "library": destination.name,
                "formula": formula,
                "version": version,
                "original_sha256": sha256(source),
            })

        sources[source] = destination
        queue.append(source)

        return destination

    register(executable, executable)

    for library in sorted(library_dir.glob("*.dylib")):
        source = library.resolve(strict=True)
        register(source, source)

    # Discover the complete linked dependency graph before
    # modifying any install names or runpaths.
    index = 0

    while index < len(queue):
        source = queue[index]
        index += 1

        destination = sources[source]
        paths = rpaths(destination)
        replacements = []

        for dependency in dependencies(destination):
            if system_library(dependency):
                continue

            resolved = resolve_dependency(
                dependency,
                source,
                executable,
                library_dir,
                paths,
            )

            if resolved in sources:
                target = sources[resolved]

            elif dependency_cellar(resolved) is not None:
                name = Path(dependency).name
                target = register(
                    resolved,
                    library_dir / name,
                )

            else:
                raise RuntimeError(
                    f"Unexpected external dependency: {resolved}"
                )

            relative = os.path.relpath(
                target,
                destination.parent,
            )

            replacement = "@loader_path/" + relative

            if dependency != replacement:
                replacements.append((
                    dependency,
                    replacement,
                ))

        changes[destination] = (replacements, paths)

    # Rewrite all non-system dependencies to SDK-relative paths.
    for destination, (replacements, paths) in changes.items():
        command = ["install_name_tool"]

        if destination.suffix == ".dylib":
            command.extend([
                "-id",
                "@rpath/" + destination.name,
            ])

        for original, replacement in replacements:
            command.extend([
                "-change",
                original,
                replacement,
            ])

        for path in sorted(set(paths)):
            command.extend([
                "-delete_rpath",
                path,
            ])

        if len(command) > 1:
            destination.chmod(0o755)
            run(*command, destination)

        print("RELOCATED:", destination.relative_to(sdk))

    # Modified Mach-O files need fresh signatures,
    # especially on Apple Silicon.
    for destination in changes:
        run(
            "codesign",
            "--force",
            "--sign", "-",
            "--timestamp=none",
            destination,
        )

    # Audit every binary, not just the main executable.
    for destination in changes:
        architectures = verify_architecture(destination)

        assert architectures == [args.arch], destination

        if rpaths(destination):
            raise RuntimeError(
                f"Unexpected remaining runpaths: {destination}"
            )

        for dependency in dependencies(destination):
            if system_library(dependency):
                continue

            if not dependency.startswith("@loader_path/"):
                raise RuntimeError(
                    f"Non-relocatable reference: {dependency}"
                )

            resolved = expand_path(
                dependency,
                destination,
                executable,
            ).resolve(strict=True)

            if not within(resolved, sdk):
                raise RuntimeError(
                    f"Dependency escaped SDK: {resolved}"
                )

            assert resolved.is_file()

        run(
            "codesign",
            "--verify",
            "--strict",
            destination,
        )

        print("VERIFIED:", destination.relative_to(sdk))

    # Retain dependency provenance and available license notices.
    metadata = sdk / "share/nord-toolkit/runtime"
    metadata.mkdir(parents=True, exist_ok=True)

    license_root = (
        sdk / "share/licenses/nord-toolkit/runtime"
    )

    formulas = sorted({
        (entry["formula"], entry["version"])
        for entry in provenance
    })

    for formula, version in formulas:
        keg = license_sources[(formula, version)]
        destination = license_root / formula / version

        for item in keg.iterdir():
            if not item.is_file():
                continue

            if item.name.upper().startswith((
                "LICENSE",
                "COPYING",
                "COPYRIGHT",
                "NOTICE",
            )):
                destination.mkdir(
                    parents=True,
                    exist_ok=True,
                )

                shutil.copy2(
                    item,
                    destination / item.name,
                )

    for formula, version in formulas:
        destination = license_root / formula / version

        if not destination.is_dir() or not any(
            item.is_file() for item in destination.iterdir()
        ):
            raise RuntimeError(
                f"Missing redistribution notice: {formula} {version}"
            )

        print("LICENSE INCLUDED:", formula, version)

    for entry in provenance:
        entry["bundled_sha256"] = sha256(
            library_dir / entry["library"]
        )

    manifest = {
        "architecture": args.arch,
        "third_party_libraries": sorted(
            provenance,
            key=lambda entry: entry["library"],
        ),
        "verified_binary_count": len(changes),
    }

    (metadata / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n"
    )

    print("BUNDLED LIBRARIES:", len(provenance))
    print("VERIFIED BINARIES:", len(changes))
    print("ALL LINKED RUNTIME DEPENDENCIES RELOCATED")


if __name__ == "__main__":
    main()
