import os
import shutil
import subprocess
import tempfile
from pathlib import Path


def section(path, first, last):
    text = path if isinstance(path, str) else path.read_text(encoding="utf-8")
    start = text.index(first)
    return text[start:text.index(last, start)]


def main():
    tests = Path(__file__).resolve().parent
    source = tests.parents[3]
    compiler = os.environ.get("CXX") or shutil.which("cl") or "c++"
    forward = (tests.parent / "jel_forward.cpp").read_text(encoding="utf-8")
    validation = section(forward, "void forwardMessages(", "const auto options =")
    for token in ("forbidsForward", "allowsForward", "allowsForwarding",
                  "isJelNoForwards", "isFullJelForwardNeeded", "ttlSeconds"):
        assert token not in validation, token
    with tempfile.TemporaryDirectory(prefix="jel-forward-") as directory:
        sync = tests.parent / "jel_sync.cpp"
        loader = source / "storage/localimageloader.cpp"
        parts = (
            section(sync, "constexpr auto kDownloadWaitStep", "struct ActiveDocumentDownload"),
            section(sync, "[[nodiscard]] DownloadWaitResult WaitForDownload(",
                    "[[nodiscard]] bool SameFilePath("),
            section(loader, "bool SendingAlbum::prepareTogether()", "void SendingAlbum::fillMedia("),
            "namespace JelForwardSource {\nbool NeedsCopy(not_null<HistoryItem*> item);\n"
            + section(forward, "bool isJelForwardNeeded(const HistoryItemsList &items)",
                      "void forwardMessages(")
            + section(forward, "bool NeedsCopy(", "std::vector<Chunk> Prepare(")
            + "}\n",
        )
        (Path(directory) / "forward_under_test.h").write_text("\n".join(parts), encoding="utf-8")
        exe = Path(directory) / ("test.exe" if os.name == "nt" else "test")
        if Path(compiler).stem.lower() == "cl":
            flags = ["/nologo", "/std:c++20", "/EHsc", f"/Fe{exe}", f"/I{source}", "/I."]
        else:
            flags = ["-std=c++20", "-pthread", "-o", str(exe), f"-I{source}", "-I."]
        subprocess.run([compiler, *flags, str(tests / "forward_test.cpp")],
                       cwd=directory, check=True)
        subprocess.run([str(exe)], cwd=directory, check=True)


if __name__ == "__main__":
    main()
