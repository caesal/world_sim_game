#!/usr/bin/env python3
"""Copy, relink, and audit a self-contained macOS app dylib closure."""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile


SYSTEM_PREFIXES = ("/System/Library/", "/usr/lib/")
APP_RPATH = "@executable_path/../Frameworks"


def run(*args: str) -> str:
    result = subprocess.run(args, check=False, text=True, capture_output=True)
    if result.returncode:
        detail = result.stderr.strip() or result.stdout.strip()
        raise RuntimeError(f"command failed ({result.returncode}): {' '.join(args)}\n{detail}")
    return result.stdout


def dependencies(path: Path) -> list[str]:
    result: list[str] = []
    for line in run("otool", "-L", str(path)).splitlines()[1:]:
        value = line.strip().split(" (", 1)[0]
        if value:
            result.append(value)
    return result


def install_id(path: Path) -> str | None:
    lines = run("otool", "-D", str(path)).splitlines()
    return lines[1].strip() if len(lines) > 1 else None


def rpaths(path: Path) -> list[str]:
    lines = run("otool", "-l", str(path)).splitlines()
    result: list[str] = []
    for index, line in enumerate(lines):
        if line.strip() != "cmd LC_RPATH":
            continue
        for candidate in lines[index + 1:index + 5]:
            match = re.match(r"\s*path (.+) \(offset \d+\)\s*$", candidate)
            if match:
                result.append(match.group(1))
                break
    return result


def is_system(path: Path) -> bool:
    value = str(path)
    return any(value.startswith(prefix) for prefix in SYSTEM_PREFIXES)


def expand_token(value: str, loader: Path, executable: Path) -> Path | None:
    if value == "@loader_path":
        return loader.parent
    if value.startswith("@loader_path/"):
        return loader.parent / value[len("@loader_path/"):]
    if value == "@executable_path":
        return executable.parent
    if value.startswith("@executable_path/"):
        return executable.parent / value[len("@executable_path/"):]
    if value.startswith("/"):
        return Path(value)
    return None


def stable_unique_paths(values: list[Path]) -> list[Path]:
    result: list[Path] = []
    for value in values:
        resolved = value.resolve()
        if resolved in result:
            continue
        result.append(resolved)
    return result


def effective_search_dirs(image: Path, executable: Path,
                          inherited: list[Path]) -> list[Path]:
    result = list(inherited)
    for value in rpaths(image):
        expanded = expand_token(value, image, executable)
        if expanded:
            result.append(expanded)
    return stable_unique_paths(result)


def dependency_matches(value: str, search_dirs: list[Path]) -> list[Path]:
    if not value.startswith("@rpath/"):
        return []
    suffix = value[len("@rpath/"):]
    return [directory / suffix for directory in search_dirs
            if (directory / suffix).is_file()]


def resolve_dependency(value: str, loader: Path, executable: Path,
                       search_dirs: list[Path]) -> Path | None:
    direct = expand_token(value, loader, executable)
    if direct:
        return direct.resolve() if direct.is_file() else None
    for candidate in dependency_matches(value, search_dirs):
        if candidate.is_file():
            return candidate.resolve()
    return None


def ensure_writable(path: Path) -> None:
    path.chmod(path.stat().st_mode | stat.S_IWUSR)


@dataclass
class Image:
    source: Path
    destination: Path
    executable: bool = False
    inherited_rpaths: list[Path] = field(default_factory=list)
    edges: dict[str, str] = field(default_factory=dict)
    unresolved: set[str] = field(default_factory=set)


def discover_graph(executable: Path, frameworks: Path) -> dict[str, Image]:
    root = Image(executable.resolve(), executable.resolve(), True)
    images: dict[str, Image] = {"<executable>": root}
    queue = [root]
    queued = {id(root)}

    while queue:
        image = queue.pop(0)
        queued.discard(id(image))
        search_dirs = effective_search_dirs(
            image.source, root.source, image.inherited_rpaths)
        own_id = install_id(image.source)
        image.edges.clear()
        image.unresolved.clear()
        for value in dependencies(image.source):
            if own_id and value == own_id:
                continue
            resolved = resolve_dependency(
                value, image.source, root.source, search_dirs)
            if not resolved:
                if value.startswith(SYSTEM_PREFIXES):
                    continue
                image.unresolved.add(value)
                continue
            if is_system(resolved):
                continue
            name = resolved.name
            prior = images.get(name)
            if prior and prior.source.resolve() != resolved:
                raise RuntimeError(
                    "dependency basename collision: "
                    f"{name}\n  {prior.source}\n  {resolved}")
            if not prior:
                prior = Image(resolved, frameworks / name)
                images[name] = prior
            image.edges[value] = name
            merged_rpaths = stable_unique_paths(
                [*prior.inherited_rpaths, *search_dirs])
            changed_rpaths = merged_rpaths != prior.inherited_rpaths
            prior.inherited_rpaths = merged_rpaths
            if (not prior.edges or changed_rpaths) and \
                    id(prior) not in queued:
                queue.append(prior)
                queued.add(id(prior))

    failures = [
        f"{image.source}: {value}"
        for image in images.values() for value in sorted(image.unresolved)
    ]
    if failures:
        raise RuntimeError("unresolved source dependencies:\n" + "\n".join(failures))
    return images


def delete_all_rpaths(path: Path) -> None:
    while True:
        values = rpaths(path)
        if not values:
            return
        run("install_name_tool", "-delete_rpath", values[0], str(path))


def copy_and_relink(images: dict[str, Image], frameworks: Path) -> None:
    frameworks.mkdir(parents=True, exist_ok=True)
    for name, image in sorted(images.items()):
        if name == "<executable>":
            ensure_writable(image.destination)
            continue
        shutil.copy2(image.source, image.destination)
        ensure_writable(image.destination)

    for name, image in sorted(images.items()):
        destination = image.destination
        if not image.executable:
            run("install_name_tool", "-id", f"@rpath/{name}", str(destination))
        for old_value, dependency_name in sorted(image.edges.items()):
            new_value = (f"@rpath/{dependency_name}" if image.executable else
                         f"@loader_path/{dependency_name}")
            run("install_name_tool", "-change", old_value, new_value,
                str(destination))
        delete_all_rpaths(destination)
        if image.executable:
            run("install_name_tool", "-add_rpath", APP_RPATH,
                str(destination))


def resolve_bundled(value: str, loader: Path, executable: Path,
                    executable_rpaths: list[str]) -> Path | None:
    direct = expand_token(value, loader, executable)
    if direct:
        return direct.resolve()
    if value.startswith("@rpath/"):
        suffix = value[len("@rpath/"):]
        for entry in executable_rpaths:
            base = expand_token(entry, executable, executable)
            if base:
                candidate = (base / suffix).resolve()
                if candidate.is_file():
                    return candidate
    return None


def audit_closure(executable: Path, frameworks: Path,
                  images: dict[str, Image]) -> None:
    targets = [executable, *sorted(
        (image.destination for image in images.values() if not image.executable),
        key=lambda path: path.name)]
    expected_files = {path.resolve() for path in targets[1:]}
    actual_files = {path.resolve() for path in frameworks.iterdir()
                    if path.is_file() or path.is_symlink()}
    failures: list[str] = []
    if actual_files != expected_files:
        failures.append(
            "Frameworks inventory mismatch: expected="
            f"{sorted(path.name for path in expected_files)} actual="
            f"{sorted(path.name for path in actual_files)}")
    executable_rpaths = rpaths(executable)
    if executable_rpaths != [APP_RPATH]:
        failures.append(
            f"executable RPATHs must be exactly [{APP_RPATH}]: "
            f"{executable_rpaths}")
    for target in targets[1:]:
        target_rpaths = rpaths(target)
        if target_rpaths:
            failures.append(f"copied dylib retains RPATHs: {target}: {target_rpaths}")
    for target in targets:
        own_id = install_id(target)
        for value in dependencies(target):
            if own_id and value == own_id:
                continue
            if value.startswith(SYSTEM_PREFIXES):
                continue
            if value.startswith("/"):
                failures.append(f"absolute non-system dependency: {target}: {value}")
                continue
            resolved = resolve_bundled(
                value, target, executable, executable_rpaths)
            if not resolved or not resolved.is_file():
                failures.append(f"missing bundled dependency: {target}: {value}")
                continue
            if resolved.parent != frameworks.resolve() or resolved not in expected_files:
                failures.append(f"dependency escapes Frameworks: {target}: {value} -> {resolved}")
    if failures:
        raise RuntimeError("bundle closure audit failed:\n" + "\n".join(failures))


def bundle(executable: Path, frameworks: Path) -> list[Image]:
    images = discover_graph(executable, frameworks)
    copy_and_relink(images, frameworks)
    audit_closure(executable, frameworks, images)
    return sorted(
        (image for image in images.values() if not image.executable),
        key=lambda image: image.destination.name)


def resolver_self_test() -> None:
    with tempfile.TemporaryDirectory(prefix="world-sim-rpath-") as root_value:
        root = Path(root_value)
        first = root / "z-declared-first"
        second = root / "a-declared-second"
        missing = root / "m-missing"
        loader = root / "loader.dylib"
        executable = root / "world_sim"
        first.mkdir()
        second.mkdir()
        loader.touch()
        executable.touch()
        selected = first / "libordered.dylib"
        alternate = second / "libordered.dylib"
        selected.touch()
        alternate.write_bytes(b"distinct")
        ordered = [first, second]
        matches = dependency_matches("@rpath/libordered.dylib", ordered)
        resolved = resolve_dependency(
            "@rpath/libordered.dylib", loader, executable, ordered)
        if matches != [selected, alternate] or resolved != selected.resolve():
            raise RuntimeError("ordered RPATH resolver did not select first valid path")
        resolved = resolve_dependency(
            "@rpath/libordered.dylib", loader, executable,
            list(reversed(ordered)))
        if resolved != alternate.resolve():
            raise RuntimeError("reversed RPATH order did not select declared first path")
        resolved = resolve_dependency(
            "@rpath/libordered.dylib", loader, executable,
            [missing, second])
        if resolved != alternate.resolve():
            raise RuntimeError("missing first RPATH did not fall through")
        alternate.unlink()
        alias = second / "libordered.dylib"
        alias.symlink_to(selected)
        matches = dependency_matches("@rpath/libordered.dylib", ordered)
        if matches != [selected, alias] or resolve_dependency(
                "@rpath/libordered.dylib", loader, executable,
                ordered) != selected.resolve():
            raise RuntimeError("stable RPATH aliases did not preserve declaration order")
        deduped = stable_unique_paths([second, first, second])
        if deduped != [second.resolve(), first.resolve()]:
            raise RuntimeError("inherited RPATH stable deduplication changed order")
    print("bundle_macos_dylibs resolver self-test: PASS")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("executable", type=Path, nargs="?")
    parser.add_argument("frameworks", type=Path, nargs="?")
    args = parser.parse_args()
    if args.self_test:
        resolver_self_test()
        return 0
    if sys.platform != "darwin":
        parser.error("macOS dylib bundling requires Darwin")
    if args.executable is None or args.frameworks is None:
        parser.error("executable and frameworks are required")
    executable = args.executable.resolve()
    frameworks = args.frameworks.resolve()
    if not executable.is_file():
        parser.error(f"executable does not exist: {executable}")
    for image in bundle(executable, frameworks):
        print(f"{image.destination.name}\t{image.source}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
