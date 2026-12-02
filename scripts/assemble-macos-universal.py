#!/usr/bin/env python3
"""Assemble a Universal 2 Nord Toolkit SDK."""

import argparse
import hashlib
import json
import re
import runpy
import shutil
import tempfile

from pathlib import Path

helpers = runpy.run_path(
    str(Path(__file__).with_name("bundle-macos-runtime.py"))
)

run = helpers["run"]
dependencies = helpers["dependencies"]
system_library = helpers["system_library"]
rpaths = helpers["rpaths"]

ARCHITECTURES = ("arm64", "x86_64")

CORE_BINARIES = (
    "bin/nord-gallery-macos",
    "lib/libnord-toolkit.1.0.dylib",
    "lib/libnord-toolkit-base.1.0.dylib",
)

MANIFEST = Path(
    "share/nord-toolkit/runtime/manifest.json"
)

LICENSES = Path(
    "share/licenses/nord-toolkit/runtime"
)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def architectures(path):
    return set(run("lipo", "-archs", path).split())


def load_manifest(root, arch):
    manifest = json.loads(
        (root / MANIFEST).read_text()
    )

    assert manifest["architecture"] == arch

    for entry in manifest["third_party_libraries"]:
        path = root / "lib" / entry["library"]

        assert path.is_file(), path
        assert architectures(path) == {arch}, path
        assert sha256(path) == entry["bundled_sha256"], path

    return manifest


def dependency_names(manifest):
    return {
        entry["library"]
        for entry in manifest["third_party_libraries"]
    }


CMAKE_EXPORT = Path(
    "lib/cmake/NordToolkit/NordToolkitTargets.cmake"
)


def normalize_cmake_export(path):
    text = path.read_text()

    normalized, count = re.subn(
        r"(?m)^cmake_policy\(VERSION 2\.8\.12\.\.\.4\.[23]\)$",
        "cmake_policy(VERSION 2.8.12...4.2)",
        text,
    )

    if count != 1:
        raise RuntimeError(
            f"Unexpected CMake export policy: {path}"
        )

    return normalized


def common_files(root, manifest):
    excluded = {
        Path("lib") / name
        for name in dependency_names(manifest)
    }

    excluded.update(Path(name) for name in CORE_BINARIES)
    excluded.add(MANIFEST)

    result = {}

    for path in root.rglob("*"):
        relative = path.relative_to(root)

        if relative in excluded:
            continue

        if relative == LICENSES or LICENSES in relative.parents:
            continue

        if path.is_symlink():
            result[str(relative)] = (
                "symlink",
                str(path.readlink()),
            )
        elif path.is_file():
            digest = (
                hashlib.sha256(
                    normalize_cmake_export(path).encode("utf-8")
                ).hexdigest()
                if relative == CMAKE_EXPORT
                else sha256(path)
            )

            result[str(relative)] = (
                "file",
                digest,
            )

    return result


def verify_dependencies(binary, location, sdk):
    assert not rpaths(binary), binary

    for dependency in dependencies(binary):
        if system_library(dependency):
            continue

        if not dependency.startswith("@loader_path/"):
            raise RuntimeError(
                f"Unexpected dependency: {dependency}"
            )

        target = (
            location.parent
            / dependency[len("@loader_path/"):]
        ).resolve(strict=True)

        assert target.is_file(), target
        assert sdk in target.parents, target


def main():
    parser = argparse.ArgumentParser()

    parser.add_argument("--arm64", required=True, type=Path)
    parser.add_argument("--x86_64", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)

    args = parser.parse_args()

    roots = {
        arch: getattr(args, arch).resolve(strict=True)
        for arch in ARCHITECTURES
    }

    output = args.output.resolve()

    assert not output.exists()

    manifests = {
        arch: load_manifest(roots[arch], arch)
        for arch in ARCHITECTURES
    }

    # Verify all common SDK headers, fonts, CMake exports
    # and other architecture-independent resources.
    left = common_files(roots["arm64"], manifests["arm64"])
    right = common_files(roots["x86_64"], manifests["x86_64"])

    differences = sorted(
        key for key in set(left) | set(right)
        if left.get(key) != right.get(key)
    )

    if differences:
        raise RuntimeError(
            "Common SDK files differ:\n"
            + "\n".join(differences)
        )

    print("COMMON SDK RESOURCES VERIFIED")

    shutil.copytree(
        roots["arm64"],
        output,
        symlinks=True,
    )

    # Normalize the installed export as well as its comparison.
    export = output / CMAKE_EXPORT

    export.write_text(normalize_cmake_export(export))

    print("CMAKE EXPORT POLICY NORMALIZED")

    # Remove the original flat third-party runtime.
    for name in dependency_names(manifests["arm64"]):
        (output / "lib" / name).unlink()

    if (output / LICENSES).exists():
        shutil.rmtree(output / LICENSES)

    runtime_metadata = output / MANIFEST.parent

    # Keep each previously validated dependency closure.
    for arch in ARCHITECTURES:
        source = roots[arch]
        destination = output / "lib" / arch

        destination.mkdir()

        for name in sorted(dependency_names(manifests[arch])):
            shutil.copy2(
                source / "lib" / name,
                destination / name,
            )

        if (source / LICENSES).exists():
            shutil.copytree(
                source / LICENSES,
                output / LICENSES / arch,
                symlinks=True,
            )

        shutil.copy2(
            source / MANIFEST,
            runtime_metadata / f"manifest-{arch}.json",
        )

        for library in destination.glob("*.dylib"):
            assert architectures(library) == {arch}

            verify_dependencies(
                library,
                library,
                output,
            )

            run(
                "codesign",
                "--verify",
                "--strict",
                library,
            )

            print("VERIFIED RUNTIME:", arch, library.name)

    # Redirect each toolkit slice to its matching runtime,
    # then combine the slices into universal Mach-O files.
    with tempfile.TemporaryDirectory() as temp:
        staging = Path(temp)

        for relative in CORE_BINARIES:
            slices = []

            for arch in ARCHITECTURES:
                source = roots[arch] / relative

                assert architectures(source) == {arch}

                thin = staging / (
                    arch + "-" + source.name
                )

                shutil.copy2(source, thin)
                thin.chmod(0o755)

                command = ["install_name_tool"]

                names = dependency_names(manifests[arch])

                for dependency in dependencies(thin):
                    if system_library(dependency):
                        continue

                    name = Path(dependency).name

                    if name not in names:
                        continue

                    prefix = dependency.rsplit("/", 1)[0]

                    replacement = f"{prefix}/{arch}/{name}"

                    command.extend([
                        "-change",
                        dependency,
                        replacement,
                    ])

                if len(command) > 1:
                    run(*command, thin)

                slices.append(thin)

            destination = output / relative

            merged = staging / (
                "universal-" + destination.name
            )

            run(
                "lipo",
                "-create",
                *slices,
                "-output",
                merged,
            )

            shutil.copy2(merged, destination)
            destination.chmod(0o755)

            run(
                "codesign",
                "--force",
                "--sign", "-",
                "--timestamp=none",
                destination,
            )

            assert architectures(destination) == set(
                ARCHITECTURES
            )

            run(
                "codesign",
                "--verify",
                "--strict",
                destination,
            )

            print("UNIVERSAL 2 ASSEMBLED:", relative)

        # Every core binary must be universal before checking
        # architecture compatibility across dependencies.
        for relative in CORE_BINARIES:
            destination = output / relative

            # Audit each slice's actual load commands.
            for arch in ARCHITECTURES:
                audit = staging / (
                    "audit-" + arch + "-" + destination.name
                )

                run(
                    "lipo",
                    destination,
                    "-thin", arch,
                    "-output", audit,
                )

                verify_dependencies(
                    audit,
                    destination,
                    output,
                )

                for dependency in dependencies(audit):
                    if system_library(dependency):
                        continue

                    target = (
                        destination.parent
                        / dependency[len("@loader_path/"):]
                    ).resolve(strict=True)

                    target_arches = architectures(target)

                    assert arch in target_arches, (
                        arch,
                        dependency,
                        target_arches,
                    )

            print("UNIVERSAL 2 VERIFIED:", relative)

    manifest = {
        "architectures": list(ARCHITECTURES),
        "universal_binaries": [
            {
                "path": name,
                "sha256": sha256(output / name),
            }
            for name in CORE_BINARIES
        ],
        "runtime_dependencies": {
            arch: {
                "directory": f"lib/{arch}",
                "count": len(dependency_names(manifests[arch])),
                "source_manifest": f"manifest-{arch}.json",
            }
            for arch in ARCHITECTURES
        },
    }

    (output / MANIFEST).write_text(
        json.dumps(manifest, indent=2) + "\n"
    )

    print("ALL UNIVERSAL 2 SDK STRUCTURAL CHECKS PASSED")


if __name__ == "__main__":
    main()
