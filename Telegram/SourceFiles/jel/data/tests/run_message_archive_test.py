import os
import shutil
import subprocess
import tempfile
from pathlib import Path


def main():
    tests = Path(__file__).resolve().parent
    data = tests.parent
    sqlite = data.parent / "libs" / "sqlite"
    entities = (data / "entities.h").read_text(encoding="utf-8")
    database = (data / "jel_database.cpp").read_text(encoding="utf-8")
    schema = database[database.index('make_index("idx_deleted_message_'):
                      database.index("make_table<DeletedDialog>")].rstrip().rstrip(",")
    queries = database[database.index("void addEditedMessage("):
                       database.index("void removeDeletedMessage(")]
    compiler = os.environ.get("CXX") or next(
        (path for name in ("cl", "clang++", "g++")
         if (path := shutil.which(name))), None,
    )
    if not compiler:
        raise RuntimeError("Run in a compiler environment or set CXX.")
    with tempfile.TemporaryDirectory(prefix="jel-archive-test-") as directory:
        out = Path(directory)
        (out / "archive_under_test.h").write_text(
            entities[entities.index("using ID ="):entities.index("class DeletedDialog")]
            + 'auto storage = make_storage(":memory:",\n' + schema + ");\n"
            + queries, encoding="utf-8",
        )
        source = tests / "message_archive_test.cpp"
        exe = out / ("test.exe" if os.name == "nt" else "test")
        if Path(compiler).stem.lower() == "cl":
            build = [compiler, "/nologo", "/std:c++20", "/EHsc", "/bigobj",
                     "/permissive-", "/utf-8", f"/I{out}", f"/I{sqlite}",
                     f"/Fe{exe}", source, sqlite / "sqlite3.c"]
        else:
            subprocess.run([os.environ.get("CC", "cc"), "-c", sqlite / "sqlite3.c",
                            "-o", "sqlite.o"], check=True, cwd=out)
            build = [compiler, "-std=c++20", "-I", out, "-I", sqlite,
                     source, "sqlite.o", "-pthread", "-ldl", "-o", exe]
        subprocess.run(build, check=True, cwd=out)
        subprocess.run([exe], check=True, cwd=out)


if __name__ == "__main__":
    main()
