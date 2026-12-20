"""Offline trust setup and restricted Ed25519 release signing for GummyGram."""

import argparse
import base64
import getpass
import json
import os
from pathlib import Path
import struct
import sys
import time

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey

from gummy_updates import PUBLIC, release_info


ROOT = "gummy-root-private.pem"
SIGNER = "gummy-release-private.pem"
LOCAL_KEYS = Path(os.environ.get("LOCALAPPDATA") or Path.home()) / "GummyGramKeys/stable-1"


def new_directory(path):
    path = path.resolve()
    if any((parent / ".git").exists() for parent in [path, *path.parents]):
        raise ValueError("Choose a new private directory outside any Git checkout")
    path.mkdir(mode=0o700, parents=True, exist_ok=False)
    return path


def save_private(path, key, password):
    pem = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                            serialization.BestAvailableEncryption(password))
    with os.fdopen(os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY | getattr(os, "O_BINARY", 0),
                           0o600), "wb") as f:
        f.write(pem)


def public_pem(key):
    return key.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo)


def public_x(key):
    point = key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    return base64.urlsafe_b64encode(point).rstrip(b"=").decode("ascii")


def read_public(directory, *, allow_expired=False):
    if ((directory / "manifest.min.json").stat().st_size > 256 * 1024
            or (directory / "manifest.sig").stat().st_size != 64
            or (directory / "root-public.pem").stat().st_size > 1024):
        raise ValueError("Invalid public trust file size")
    pem = (directory / "root-public.pem").read_bytes()
    root = serialization.load_pem_public_key(pem)
    if (not isinstance(root, Ed25519PublicKey) or pem != root.public_bytes(
            serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo)):
        raise ValueError("Expected a single canonical Ed25519 public key")
    data = (directory / "manifest.min.json").read_bytes()
    root.verify((directory / "manifest.sig").read_bytes(), data)
    manifest = json.loads(data)
    version = manifest["manifest_version"]
    key_id = f"gummy-stable-{version}"
    if (json.dumps(manifest, separators=(",", ":")).encode("ascii") != data
            or type(manifest["format"]) is not int or manifest["format"] != 1
            or type(version) is not int or not 1 <= version <= 0xFFFFFFFF
            or manifest["channels"] != {"stable": [[key_id]]}
            or len(manifest["keys"]) != 1 or manifest["keys"][0]["id"] != key_id
            or manifest["keys"][0]["alg"] != "Ed25519"
            or not isinstance(manifest["revoked"], list) or len(manifest["revoked"]) > 64
            or key_id in manifest["revoked"]
            or not all(isinstance(key, str) and 0 < len(key) <= 64 for key in manifest["revoked"])):
        raise ValueError("Not a dedicated GummyGram stable manifest")
    for expiry in (manifest["expires"], manifest["keys"][0].get("expires", 0)):
        if type(expiry) is not int or expiry < 0 or (expiry and expiry <= time.time() and not allow_expired):
            raise ValueError("Expired or invalid update trust material")
    signer = base64.b64decode(manifest["keys"][0]["x"] + "=", altchars=b"-_", validate=True)
    if len(signer) != 32 or signer == root.public_bytes(
            serialization.Encoding.Raw, serialization.PublicFormat.Raw):
        raise ValueError("The release signer must be independent of the offline root")
    return manifest, data


def create_keys(destination, password, previous=None, root_path=None, *, install_public=None):
    if not password:
        raise ValueError("A key passphrase is required")
    if install_public is not None and (install_public.exists() or install_public.is_symlink()):
        raise ValueError("Public trust already exists. Refusing to replace the installed root")
    if previous:
        old, _ = read_public(previous, allow_expired=True)
        root = serialization.load_pem_private_key(root_path.read_bytes(), password)
        if (not isinstance(root, Ed25519PrivateKey)
                or public_pem(root) != (previous / "root-public.pem").read_bytes()):
            raise ValueError("Root does not match the previous manifest")
        number = old["manifest_version"] + 1
        revoked = old["revoked"] + [old["keys"][0]["id"]]
        if len(revoked) > 64 or number > 0xFFFFFFFF:
            raise ValueError("Manifest rotation limit reached")
    else:
        root = Ed25519PrivateKey.generate()
        number, revoked = 1, []
    destination = new_directory(destination)
    if not previous:
        save_private(destination / ROOT, root, password)
    signer = Ed25519PrivateKey.generate()
    save_private(destination / SIGNER, signer, password)
    key_id = f"gummy-stable-{number}"
    data = json.dumps({
        "format": 1, "manifest_version": number, "issued": int(time.time()), "expires": 0,
        "keys": [{"id": key_id, "alg": "Ed25519", "x": public_x(signer)}],
        "channels": {"stable": [[key_id]]}, "revoked": revoked,
    }, separators=(",", ":")).encode("ascii")
    signature = root.sign(data)
    for public in (destination / "public", install_public):
        if public is None:
            continue
        public.mkdir()
        (public / "root-public.pem").write_bytes(public_pem(root))
        (public / "manifest.min.json").write_bytes(data)
        (public / "manifest.sig").write_bytes(signature)
        read_public(public)


def sign(public, request, key_bytes, build, password=None):
    manifest, data = read_public(public)
    # Packer signing input: v2, stable, Windows x64, build with counter zero.
    header = struct.Struct("<4sIBBBQQI")
    if len(request) != header.size + len(data) + 32:
        raise ValueError("Bad signing input length")
    magic, fmt, channel, system, arch, version, _, length = header.unpack_from(request)
    if ((magic, fmt, channel, system, arch, version) != (b"TDUP", 2, 0, 0, 1, build << 32)
            or length != len(data) or request[header.size:-32] != data):
        raise ValueError("Refusing to sign a different channel, target, version or manifest")
    key = serialization.load_pem_private_key(key_bytes, password)
    if (not isinstance(key, Ed25519PrivateKey) or public_x(key) != manifest["keys"][0]["x"]):
        raise ValueError("Release signer does not match the authorized public key")
    return key.sign(request)


def prompt_password(prompt):
    if not sys.stdin.isatty():
        raise ValueError("Enter the passphrase in an interactive terminal")
    return getpass.getpass(prompt)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    init = commands.add_parser("init")
    init.add_argument("destination", nargs="?", type=Path, default=LOCAL_KEYS)
    init.add_argument("--install-public", action="store_true",
                      help="Add only the three public trust files to this checkout")
    rotate = commands.add_parser("rotate")
    rotate.add_argument("destination", type=Path)
    rotate.add_argument("--public", type=Path, default=PUBLIC)
    rotate.add_argument("--root", type=Path, required=True)
    verify = commands.add_parser("verify")
    verify.add_argument("--public", type=Path, default=PUBLIC)
    release = commands.add_parser("sign")
    release.add_argument("--public", type=Path, default=PUBLIC)
    release.add_argument("--request", type=Path, required=True)
    release.add_argument("--output", type=Path, required=True)
    release.add_argument("--key-file", type=Path, help="Local signing only; CI uses GUMMY_RELEASE_KEY")
    args = parser.parse_args()
    if args.command == "verify":
        manifest, _ = read_public(args.public)
        print(f"Root signature verified. Authorized signer: {manifest['keys'][0]['id']}")
    elif args.command == "sign":
        _, build = release_info()
        if args.request.stat().st_size > 512 * 1024:
            raise ValueError("Signing request is too large")
        pem = (args.key_file.read_bytes() if args.key_file
               else os.environ.pop("GUMMY_RELEASE_KEY", "").encode("ascii"))
        if not pem:
            raise ValueError("Missing release signing key")
        password = None
        if args.key_file and pem.startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"):
            password = prompt_password("Release key passphrase: ").encode("utf-8")
        signature = sign(args.public, args.request.read_bytes(), pem, build, password)
        with args.output.open("xb") as f:
            f.write(signature)
    else:
        password = prompt_password("Key passphrase: ")
        if args.command == "init":
            if len(password) < 16 or password != prompt_password("Confirm passphrase: "):
                raise ValueError("Use matching passphrases of at least 16 characters")
            create_keys(args.destination, password.encode("utf-8"),
                        install_public=PUBLIC if args.install_public else None)
        else:
            create_keys(args.destination, password.encode("utf-8"), args.public, args.root)
        if args.command == "init" and args.install_public:
            print(f"Verified public trust installed in {PUBLIC}.")
        else:
            print("Copy ONLY the three files from public/ to Telegram/Resources/gummy-update/.")
        print(f"Encrypted private keys: {args.destination.resolve()}")
        print("Keep the root and passphrase private. Nothing was uploaded.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, TypeError, InvalidSignature, KeyError, OSError) as error:
        raise SystemExit(f"Key operation failed: {error or 'Invalid signature'}") from None
