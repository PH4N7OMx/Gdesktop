import hashlib
import json
from pathlib import Path
import secrets
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import gummy_updates as updates

try:
    import gummy_update_keys as keys
except ModuleNotFoundError as error:
    if error.name != "cryptography":
        raise
    keys = None


class ReleaseTests(unittest.TestCase):
    def test_only_stable_bounded_versions(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "version"
            data = ("AppVersionStr 7.5.3\nAlphaVersion 0\nBetaChannel 0\n"
                    "GummyRevision 2\nGummyBuild 10002\n")
            path.write_text(data)
            self.assertEqual(updates.release_info(path), ("7.5.3.2", 10002))
            for change in ("BetaChannel 1", "AlphaVersion 5", "GummyRevision 0",
                           "GummyRevision 65536", "GummyBuild 1016", "GummyBuild 1000000000"):
                field = change.split()[0]
                path.write_text("\n".join(change if line.startswith(field) else line
                                          for line in data.splitlines()))
                with self.subTest(change=change), self.assertRaises(ValueError):
                    updates.release_info(path)

    def test_release_requires_new_tag_and_build(self):
        with tempfile.TemporaryDirectory() as temp:
            package = Path(temp) / "td-update-win-x64-10001"
            package.write_bytes(b"previous package")
            previous = Path(temp) / updates.INDEX
            previous.write_bytes(updates.make_index("7.5.3.1", 10001, package))
            updates.check_previous("7.5.3.2", 10002, previous, "v7.5.3.1")
            for version, build, tag in (("7.5.3.1", 10002, "v7.5.3.1"),
                                        ("7.5.4.1", 10001, "v7.5.3.1"),
                                        ("7.6.0.1", 10000, "v7.5.3.1"),
                                        ("7.6.0.1", 10002, "v7.5.2.1")):
                with self.subTest(version=version, build=build, tag=tag), self.assertRaises(ValueError):
                    updates.check_previous(version, build, previous, tag)

    def test_published_index_pins_exact_package(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            package = directory / "td-update-win-x64-10002"
            package.write_bytes(b"package A")
            index = directory / updates.INDEX
            index.write_bytes(updates.make_index("7.5.3.2", 10002, package))
            updates.verify_assets(directory, "7.5.3.2", 10002)
            with self.assertRaises(ValueError):
                updates.verify_assets(directory, "7.5.3.3", 10002)
            package.write_bytes(b"package B")
            with self.assertRaises(ValueError):
                updates.verify_assets(directory, "7.5.3.2", 10002)

    def test_distribution_refuses_profile_and_wrong_architecture(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            pe = bytearray(160)
            pe[:2] = b"MZ"
            struct.pack_into("<I", pe, 0x3c, 128)
            pe[128:134] = b"PE\0\0\x64\x86"
            for name in updates.WINDOWS_FILES:
                path = folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(pe)
            updates.check_distribution(folder)
            pe[132:134] = b"\x4c\x01"
            (folder / "Updater.exe").write_bytes(pe)
            with self.assertRaisesRegex(ValueError, "x64"):
                updates.check_distribution(folder)
            (folder / "tdata").mkdir()
            (folder / "tdata/settings0").write_bytes(b"not part of a release")
            with self.assertRaisesRegex(ValueError, "distribution mismatch"):
                updates.check_distribution(folder)


@unittest.skipUnless(keys, "Signed builds require Python cryptography")
class TrustTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.first = self.folder / "first"
        self.password = secrets.token_hex(24).encode()
        keys.create_keys(self.first, self.password)
        self.public = self.first / "public"
        self.secret = (self.first / keys.SIGNER).read_bytes()

    def request(self, public, *, channel=0, system=0, arch=1, build=10002, counter=0):
        data = (public / "manifest.min.json").read_bytes()
        header = struct.pack("<4sIBBBQQI", b"TDUP", 2, channel, system, arch,
                             (build << 32) | counter, 1700000000, len(data))
        return header + data + hashlib.sha256(b"sample payload").digest()

    def test_both_private_keys_require_the_local_passphrase(self):
        for name in (keys.ROOT, keys.SIGNER):
            pem = (self.first / name).read_bytes()
            with self.assertRaises(TypeError):
                keys.serialization.load_pem_private_key(pem, None)
            with self.assertRaises(ValueError):
                keys.serialization.load_pem_private_key(pem, b"wrong")
            keys.serialization.load_pem_private_key(pem, self.password)
        with self.assertRaises(FileExistsError):
            keys.create_keys(self.first, self.password)
        (self.folder / ".git").mkdir()
        with self.assertRaises(ValueError):
            keys.create_keys(self.folder / "inside", self.password)

    def test_install_exports_only_public_trust_and_refuses_to_replace_it(self):
        checkout = self.folder / "checkout"
        checkout.mkdir()
        (checkout / ".git").mkdir()
        installed = checkout / "gummy-update"
        private = self.folder / "private"
        keys.create_keys(private, self.password, install_public=installed)
        self.assertEqual({p.name for p in installed.iterdir()},
                         {"manifest.sig", "manifest.min.json", "root-public.pem"})
        self.assertEqual(keys.read_public(installed), keys.read_public(private / "public"))
        with self.assertRaisesRegex(ValueError, "already exists"):
            keys.create_keys(self.folder / "other", self.password, install_public=installed)
        self.assertFalse((self.folder / "other").exists())

    def test_signer_rejects_other_release_requests(self):
        valid = self.request(self.public)
        for request in (self.request(self.public, channel=1), self.request(self.public, system=2),
                        self.request(self.public, arch=0), self.request(self.public, build=10001),
                        self.request(self.public, counter=1), valid[:-1], valid + b"x",
                        valid.replace(b"gummy-stable-1", b"gummy-stable-2")):
            with self.assertRaises(ValueError):
                keys.sign(self.public, request, self.secret, 10002, self.password)
        signature = keys.sign(self.public, valid, self.secret, 10002, self.password)
        key = keys.serialization.load_pem_private_key(self.secret, self.password)
        ci_secret = key.private_bytes(keys.serialization.Encoding.PEM, keys.serialization.PrivateFormat.PKCS8,
                                      keys.serialization.NoEncryption())
        self.assertEqual(keys.sign(self.public, valid, ci_secret, 10002), signature)
        signer = key.public_key()
        signer.verify(signature, valid)
        with self.assertRaises(keys.InvalidSignature):
            signer.verify(signature, valid[:-1] + bytes([valid[-1] ^ 1]))

    def test_invalid_manifest_signature_is_rejected_even_for_rotation(self):
        (self.public / "manifest.sig").write_bytes(bytes(64))
        with self.assertRaises(keys.InvalidSignature):
            keys.read_public(self.public)
        with self.assertRaises(keys.InvalidSignature):
            keys.create_keys(self.folder / "second", self.password, self.public, self.first / keys.ROOT)

    def test_rotation_keeps_root_and_excludes_old_signer(self):
        second = self.folder / "second"
        keys.create_keys(second, self.password, self.public, self.first / keys.ROOT)
        public = second / "public"
        self.assertEqual((public / "root-public.pem").read_bytes(), (self.public / "root-public.pem").read_bytes())
        self.assertFalse((second / keys.ROOT).exists())
        manifest, _ = keys.read_public(public)
        self.assertEqual(manifest["revoked"], ["gummy-stable-1"])
        self.assertEqual(manifest["channels"], {"stable": [["gummy-stable-2"]]})
        request = self.request(public)
        with self.assertRaises(ValueError):
            keys.sign(public, request, self.secret, 10002, self.password)
        keys.sign(public, request, (second / keys.SIGNER).read_bytes(), 10002, self.password)

    def test_expired_or_revoked_signer_cannot_sign(self):
        root = keys.serialization.load_pem_private_key((self.first / keys.ROOT).read_bytes(), self.password)
        manifest, _ = keys.read_public(self.public)
        for change in ({"expires": 1}, {"revoked": ["gummy-stable-1"]}):
            data = json.dumps({**manifest, **change}, separators=(",", ":")).encode("ascii")
            (self.public / "manifest.min.json").write_bytes(data)
            (self.public / "manifest.sig").write_bytes(root.sign(data))
            with self.assertRaises(ValueError):
                keys.sign(self.public, self.request(self.public), self.secret, 10002, self.password)


if __name__ == "__main__":
    unittest.main()
