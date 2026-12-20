"""Exercise the real portable Windows updater without starting a Telegram session."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gummy_updates import WINDOWS_FILES, check_distribution


def snapshot(folder):
    result = {}
    for name in WINDOWS_FILES:
        with (folder / name).open("rb") as file:
            result[name] = hashlib.file_digest(file, "sha256").digest()
    return result


def seed_installation(folder, previous):
    for name in WINDOWS_FILES:
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"previous build: " + name.encode("ascii"))
    if previous:
        with zipfile.ZipFile(previous) as archive:
            remaining = 1024 ** 3
            for name in WINDOWS_FILES:
                member = archive.getinfo("GummyGram/" + name)
                if not 0 < member.file_size <= remaining:
                    raise ValueError("Invalid previous portable archive")
                remaining -= member.file_size
                with archive.open(member) as source, (folder / name).open("wb") as target:
                    shutil.copyfileobj(source, target)
        check_distribution(folder)


def smoke(source, previous=None):
    if os.name != "nt":
        raise RuntimeError("This smoke test requires Windows")
    check_distribution(source)
    with tempfile.TemporaryDirectory(prefix="GummyGram update ") as temporary:
        install = Path(temporary) / "GummyGram"
        working = Path(temporary) / "profile"
        seed_installation(install, previous)
        # The launcher promotes the verified Updater before handing off the other files.
        updater = install / "Updater.exe"
        shutil.copyfile(source / "Updater.exe", updater)
        before = snapshot(install)
        sentinels = [working / "tdata/settings0", working / "tupdates/temp/ready",
                     working / "tdata/plugins/data", install / "unrelated.txt"]
        for path in sentinels:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"unchanged")

        def apply(expected_exit):
            staging = working / "gupdates/temp"
            for name in WINDOWS_FILES:
                if name != "Updater.exe":
                    (staging / name).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(source / name, staging / name)
            (staging / "ready").write_bytes(b"1")
            (staging.parent / "auto.json").write_bytes(b"{}")
            result = subprocess.run(
                [str(updater), "-update", "-justupdate", "-exename", "GummyGram.exe"],
                cwd=working, timeout=90)
            if result.returncode != expected_exit:
                raise RuntimeError(f"Updater exited with {result.returncode}, expected {expected_exit}")
            if staging.exists() or (staging.parent / "auto.json").exists() or any(install.glob("gummy-update-*")):
                raise RuntimeError("Installation left a pending update or recovery files")
            if any(path.read_bytes() != b"unchanged" for path in sentinels):
                raise RuntimeError("The updater changed unrelated profile or installation data")

        # Windows denies replacement of the last file while this handle is open.
        with (install / "GummyGram.exe").open("rb"):
            apply(1)
        if snapshot(install) != before:
            raise RuntimeError("A failed update did not restore the previous installation")
        apply(0)
        if snapshot(install) != snapshot(source):
            raise RuntimeError("Retry did not install every file from the signed distribution")
        print("Windows portable update: rollback, retry, file hashes and profile isolation OK.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--previous", type=Path, help="Previous Windows.zip (used as data only)")
    arguments = parser.parse_args()
    smoke(arguments.directory, arguments.previous)
