"""Build GummyGram Windows update artifacts from the exact portable distribution."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from verify_jelly_runtime import architecture


TELEGRAM = Path(__file__).resolve().parents[1]
PUBLIC = TELEGRAM / "Resources/gummy-update"
INDEX = "gummygram-stable-v1.json"
MAX_DOWNLOAD = 256 * 1024 * 1024
WINDOWS_FILES = (
    "GummyGram.exe",
    "Updater.exe",
    "jelly-runtime/jelly-plugin-host.exe",
    "modules/x64/TelegramWidgetHelper.exe",
    "modules/x64/d3d/d3dcompiler_47.dll",
)


def release_info(path=TELEGRAM / "build/version"):
    fields = {}
    for line in path.read_text(encoding="ascii").splitlines():
        if not line.strip():
            continue
        key, value = line.split()
        if key in fields:
            raise ValueError(f"Duplicate {key} in {path}")
        fields[key] = value
    version = fields["AppVersionStr"]
    if (not re.fullmatch(r"[1-9]\d{0,2}\.(?:0|[1-9]\d{0,2})\.(?:0|[1-9]\d{0,2})", version)
            or fields["AlphaVersion"] != "0" or fields["BetaChannel"] != "0"):
        raise ValueError("Only stable GummyGram releases support automatic updates")
    revision = fields["GummyRevision"]
    build = fields["GummyBuild"]
    if not re.fullmatch(r"[1-9]\d{0,4}", revision) or int(revision) > 65535:
        raise ValueError("Invalid GummyRevision")
    if not re.fullmatch(r"[1-9]\d{0,8}", build) or int(build) < 1017:
        raise ValueError("Invalid GummyBuild")
    return f"{version}.{revision}", int(build)


def check_previous(version, build, previous, tag):
    if previous.stat().st_size > 16384:
        raise ValueError("Previous release index is too large")
    index = json.loads(previous.read_bytes())
    old = index["targets"]["win64"]["build"]
    if (index["schema"] != 1 or index["product"] != "GummyGram"
            or index["channel"] != "stable" or type(old) is not int
            or not 1017 <= old <= 999999999 or index["tag"] != tag
            or not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+", tag)):
        raise ValueError("Invalid previous stable release index")
    if (build <= old
            or tuple(map(int, version.split("."))) <= tuple(map(int, index["tag"][1:].split(".")))):
        raise ValueError("Both the release version and GummyBuild must increase")


def check_distribution(directory):
    if directory.is_symlink() or not directory.is_dir() or getattr(directory, "is_junction", lambda: False)():
        raise ValueError("Expected a portable directory, not a link")
    files = set()
    size = 0
    for path in directory.rglob("*"):
        if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
            raise ValueError(f"Unexpected link in distribution: {path}")
        if not path.is_dir():
            if not path.is_file() or not path.stat().st_size:
                raise ValueError(f"Invalid distribution file: {path}")
            size += path.stat().st_size
            files.add(path.relative_to(directory).as_posix())
    if files != set(WINDOWS_FILES):
        raise ValueError(f"Windows distribution mismatch: {sorted(files ^ set(WINDOWS_FILES))}")
    if size + 4096 > 1024 * 1024 * 1024:
        raise ValueError("Distribution exceeds the client unpack limit")
    for relative in WINDOWS_FILES:
        if architecture(directory / relative) != {"pe:0x8664"}:
            raise ValueError(f"Expected Windows x64: {relative}")


def make_index(version, build, package):
    size = package.stat().st_size
    if not 0 < size <= MAX_DOWNLOAD or package.name != f"td-update-win-x64-{build}":
        raise ValueError("Wrong update file name or size")
    digest = hashlib.sha256()
    with package.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(chunk)
    index = {
        "schema": 1, "product": "GummyGram", "channel": "stable", "tag": f"v{version}",
        "targets": {"win64": {"build": build, "size": size, "sha256": digest.hexdigest()}},
    }
    return json.dumps(index, sort_keys=True, separators=(",", ":")).encode("ascii")


def verify_assets(directory, version, build):
    package = directory / f"td-update-win-x64-{build}"
    index = directory / INDEX
    if index.stat().st_size > 16384 or index.read_bytes() != make_index(version, build, package):
        raise ValueError("Discovery index does not match the release and package")


def prepare(packer, public, directory, output, build):
    check_distribution(directory)
    output.mkdir(parents=True, exist_ok=True)
    name = f"td-update-win-x64-{build}.unsigned"
    # Packer writes the unsigned envelope in its working directory.
    with tempfile.TemporaryDirectory(dir=output) as temp:
        args = [str(packer.resolve()), "-channel", "stable", "-target", "win64",
                "-keys-loc", str(public.resolve()), "-version", str(build),
                "-emit-signing-input", "signing-input.bin"]
        for relative in WINDOWS_FILES:
            args.extend(["-path", (directory / relative).resolve().as_posix()])
        subprocess.run(args, cwd=temp, check=True)
        if not 0 < (Path(temp) / name).stat().st_size < MAX_DOWNLOAD:
            raise ValueError("Unsigned update is empty or too large")
        for filename in (name, "signing-input.bin"):
            (Path(temp) / filename).replace(output / filename)


def finish(packer, verifier, public, directory, request, signature, output, version, build,
           previous_public=None):
    check_distribution(directory)
    key_id = json.loads((public / "manifest.min.json").read_bytes())["channels"]["stable"][0][0]
    if not re.fullmatch(r"gummy-stable-[1-9][0-9]*", key_id) or signature.stat().st_size != 64:
        raise ValueError("Unexpected stable signer or signature length")
    name = f"td-update-win-x64-{build}"
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        shutil.copyfile(request / (name + ".unsigned"), work / (name + ".unsigned"))
        shutil.copyfile(signature, work / "stable.sig")
        subprocess.run([
            str(packer.resolve()), "-channel", "stable", "-keys-loc", str(public.resolve()),
            "-unsigned", name + ".unsigned", "-embed-signatures", f"{key_id}:stable.sig",
        ], cwd=work, check=True)
        (work / INDEX).write_bytes(make_index(version, build, work / name))
        args = [str(verifier.resolve()), "--verify", INDEX, str(directory.resolve())]
        if previous_public:
            args.append(str(previous_public.resolve()))
        subprocess.run(args, cwd=work, check=True)
        (work / name).replace(output / name)
        (work / INDEX).replace(output / INDEX)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    info = commands.add_parser("info")
    info.add_argument("--previous", type=Path)
    info.add_argument("--previous-tag")
    assets = commands.add_parser("verify-assets")
    assets.add_argument("directory", type=Path)
    for name in ("prepare", "finish"):
        step = commands.add_parser(name)
        step.add_argument("--packer", type=Path, required=True)
        step.add_argument("--public", type=Path, default=PUBLIC)
        step.add_argument("--directory", type=Path, required=True, help="Portable GummyGram folder")
        step.add_argument("--output", type=Path, required=True)
        if name == "finish":
            step.add_argument("--request", type=Path, required=True)
            step.add_argument("--signature", type=Path, required=True)
            step.add_argument("--verifier", type=Path, required=True)
            step.add_argument("--previous-public", type=Path)
    args = parser.parse_args()
    version, build = release_info()
    if args.command == "info":
        if bool(args.previous) != bool(args.previous_tag):
            parser.error("Use --previous together with --previous-tag")
        if args.previous:
            check_previous(version, build, args.previous, args.previous_tag)
        print(f"version={version}\nbuild={build}")
    elif args.command == "verify-assets":
        verify_assets(args.directory, version, build)
    elif args.command == "prepare":
        prepare(args.packer, args.public, args.directory, args.output, build)
    else:
        finish(args.packer, args.verifier, args.public, args.directory, args.request,
               args.signature, args.output, version, build, args.previous_public)


if __name__ == "__main__":
    main()
