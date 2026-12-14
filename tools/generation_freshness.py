"""Content checks for the standard full generation. dev.sh owns the build lock."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from native_sources import literal_pcs, source_files

ROOT = Path(__file__).resolve().parents[1]
ENTRY = 0x10773710
VERSION = 1


HOOK = re.compile(r"\bbool\s+try_modern_(\w+)\s*\(\s*(?:\w+::)*State\s*&\s*\w+\s*,\s*"
                  r"(?:std::)?uint32_t\s+\w+\s*\)\s*(?:noexcept\s*)?\{")
NON_CODE = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<!\w)'(?:\\.|[^'\\\n])*'""", re.S)


def hook_body(source, start):
    depth = 1
    for brace in re.finditer(r"[{}]", source[start:]):
        depth += 1 if brace[0] == "{" else -1
        if not depth:
            return source[start:start + brace.start()]
    raise ValueError("Unclosed try_modern hook")


def counting_declines(native):
    """Hooks that can count or consume an original selection before declining."""
    found = set()
    for path in source_files(native):
        text = path.read_text(errors="replace")
        if "try_modern_" not in text:
            continue
        text = NON_CODE.sub(" ", text)
        for match in HOOK.finditer(text):
            body = hook_body(text, match.end())
            last = max((m.start() for m in re.finditer(r"\breturn\s+false\b", body)), default=-1)
            if last >= 0 and re.search(r"\+\+|\+=|\w+_original_resume\s*=(?!=)", body[:last]):
                found.add(match.group(1))
    return frozenset(found)


def watched_pcs(native, checks):
    """Find literal PC comparisons, optionally excluding diagnostic sources."""
    return literal_pcs(source_files(native, checks=checks))


def generator_sources(tools):
    """Follow local imports, including imports inside audit functions and workers."""
    pending = [tools / name for name in ("compile_recomp.py", "check_jump_tables.py", "generation_freshness.py")]
    found = set()
    while pending:
        path = pending.pop()
        if path in found:
            continue
        found.add(path)
        for node in ast.walk(ast.parse(path.read_bytes(), filename=str(path))):
            if isinstance(node, ast.Import):
                names = [alias.name for alias in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module:
                names = [node.module]
            else:
                continue
            for name in names:
                dependency = tools / (name.replace(".", "/") + ".py")
                if dependency.is_file():
                    pending.append(dependency)
    return found


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inputs(export, root=ROOT):
    tools, native = root / "tools", root / "native"
    files = generator_sources(tools) | {tools / "production_routes.toml", native / "match_eng_leaves.hpp"}
    files.update(source_files(native, checks=True, suffixes={".inc"}))
    program = json.loads((export / "program.json").read_text())
    exported = {"program.json", "instructions.sqlite"}
    exported.update(segment["file"] for segment in program["segments"] if segment.get("file"))
    # SQLite can read committed data from a side file. The export must be at rest.
    for suffix in ("-wal", "-journal"):
        side = export / ("instructions.sqlite" + suffix)
        if side.exists() and side.stat().st_size:
            raise ValueError(f"Unsettled export index: {side.name}")
    return {
        **{str(path.relative_to(root)): digest(path) for path in sorted(files)},
        **{"export/" + name: digest(export / name) for name in sorted(exported)},
        "hostPCs": sorted(watched_pcs(native, checks=False)),
        "allPCs": sorted(watched_pcs(native, checks=True)),
        "countedDeclines": sorted(counting_declines(native)),
    }


def compare(label, expected, actual):
    if expected != actual:
        changed = [name for name in sorted(expected.keys() | actual.keys()) if expected.get(name) != actual.get(name)]
        raise ValueError(f"{label} changed: " + ", ".join(changed[:5]))


def write_unit(path, content):
    """Compare bytes so a truncated or non-UTF8 page can be repaired in place."""
    if path.is_symlink():
        raise ValueError(f"Unexpected generated symlink: {path.name}")
    data = content.encode()
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)
    return hashlib.sha256(data).hexdigest()


def outputs(directory, manifest):
    files = sorted(path.name for path in directory.glob("*.cpp"))
    if files != manifest["files"]:
        difference = sorted(set(files) ^ set(manifest["files"]))
        raise ValueError("Missing or unexpected generated files: " + ", ".join(difference[:5]))
    if ("program.cpp" not in files or manifest["pages"] != sum(f.startswith("page_") for f in files)
            or manifest["pages"] < 1 or manifest["missingStaticTargets"] or manifest["pendingTargets"]):
        raise ValueError("Incomplete full generation")
    result = {}
    for name in files:
        path = directory / name
        if path.is_symlink() or not path.is_file() or path.stat().st_size == 0:
            raise ValueError(f"Invalid generated unit: {name}")
        result[name] = digest(path)
    return result


def checksum(data):
    return hashlib.sha256(json.dumps(data, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def publish(directory, manifest, export, initial, rendered, root=ROOT):
    """The generator removes the prior completion marker before writing any units."""
    if initial is not None:
        generated = outputs(directory, manifest)
        compare("Emitted C++ during generation", rendered, generated)
        compare("Inputs during generation", initial, inputs(export, root))
        manifest = dict(manifest, generation={"version": VERSION, "inputs": initial, "outputs": generated})
        manifest["generationChecksum"] = checksum(manifest)
    with tempfile.TemporaryDirectory(dir=directory, prefix=".compilation-") as staging:
        temporary = Path(staging) / "compilation.json"
        temporary.write_text(json.dumps(manifest, indent=2) + "\n")
        temporary.replace(directory / "compilation.json")


def verify(export, directory, root=ROOT):
    path = directory / "compilation.json"
    if not path.is_file() or path.is_symlink():
        raise ValueError("Missing generation manifest")
    manifest = json.loads(path.read_text())
    if not isinstance(manifest, dict) or manifest.pop("generationChecksum", None) != checksum(manifest):
        raise ValueError("Unverified or damaged generation manifest")
    generation = manifest["generation"]
    if (generation["version"] != VERSION or manifest["roots"] != [ENTRY] or
            manifest["allAnalyzedInstructions"] is not True or manifest["instructionLocalTemporaries"] is not True):
        raise ValueError("Unexpected production generation options")
    compare("Generation inputs", generation["inputs"], inputs(export, root))
    compare("Generated units", generation["outputs"], outputs(directory, manifest))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("generate", "verify"))
    parser.add_argument("export", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--build", type=Path)
    args = parser.parse_args()
    if args.command == "verify":
        try:
            if args.build:
                cache = (args.build / "CMakeCache.txt").read_text()
                for key, expected in (("CM_GENERATED_DIR", args.output), ("CM_ORACLE_DIR", args.export)):
                    match = re.search(rf"^{key}:PATH=(.+)$", cache, re.M)
                    if not match or Path(match[1]).resolve() != expected.resolve():
                        sys.exit(f"Unexpected {key}. Run: cmake -S native -B .local/current/build "
                                 "-DCM_GENERATED_DIR=$PWD/.local/current/generated -DCM_ORACLE_DIR=$PWD/.local/current/export")
            verify(args.export, args.output)
        except (OSError, ValueError, TypeError, KeyError, SyntaxError) as error:
            sys.exit(f"{error}\nRun: tools/dev.sh generate")
        return

    # Capture before importing the audits, which load native entry sets at import time.
    initial = inputs(args.export)
    subprocess.run([sys.executable, str(ROOT / "tools/check_jump_tables.py"), str(args.export)], check=True)
    import compile_recomp
    compile_recomp.main([str(args.export), str(args.output), "--root", hex(ENTRY), "--all-analyzed"], initial)


if __name__ == "__main__":
    main()
