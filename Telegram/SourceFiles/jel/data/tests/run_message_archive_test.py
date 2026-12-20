import os
import shutil
import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path


def check_archive(exe, out):
    def run(mode):
        subprocess.run([exe, mode], check=True, cwd=out)

    db = out / "archive.db"
    run("save")
    run("restart")
    with sqlite3.connect(db) as connection:
        connection.executescript("""
            UPDATE SchemaVersion SET version=0;
            DROP TABLE RegexFilter;
            CREATE TABLE RegexFilter(
                id BLOB NOT NULL, text TEXT NOT NULL, enabled INTEGER NOT NULL,
                reversed INTEGER NOT NULL, caseInsensitive INTEGER NOT NULL,
                dialogId INTEGER);
            INSERT INTO RegexFilter VALUES (x'000102', 'legacy', 1, 0, 0, NULL);
            INSERT INTO RegexFilter SELECT * FROM RegexFilter;
        """)
        run("unavailable")
        assert connection.execute("SELECT version FROM SchemaVersion").fetchall() == [(0,)]
        assert connection.execute("SELECT count(*) FROM RegexFilter").fetchone() == (2,)
        connection.executescript("""
            DELETE FROM RegexFilter WHERE rowid=2;
            CREATE TRIGGER fail_version BEFORE INSERT ON SchemaVersion
            BEGIN SELECT RAISE(ABORT, 'version write failed'); END;
        """)
        run("unavailable")
        assert connection.execute("PRAGMA table_info(RegexFilter)").fetchone()[5] == 0
        connection.execute("DROP TRIGGER fail_version")
        run("migrate")
        assert connection.execute("SELECT version FROM SchemaVersion").fetchall() == [(1,)]
        assert connection.execute("PRAGMA table_info(RegexFilter)").fetchone()[5] == 1
        connection.executescript("""
            CREATE TRIGGER deny_cleanup BEFORE DELETE ON DeletedMessage
            BEGIN SELECT RAISE(ABORT, 'cleanup failed'); END;
        """)
        run("denied")
        connection.execute("DROP TRIGGER deny_cleanup")
        run("cleanup")
        connection.execute("PRAGMA journal_mode=WAL")
        connection.execute("UPDATE DeletedMessage SET text='in WAL'")
        connection.commit()
        run("copy")
        with sqlite3.connect(out / "snapshot.db") as snapshot:
            assert snapshot.execute("SELECT DISTINCT text FROM DeletedMessage").fetchall() == [
                ("in WAL",)]
        snapshot.close()
        connection.execute("UPDATE SchemaVersion SET version=99")
        connection.commit()
        run("unavailable")
        assert connection.execute("SELECT version FROM SchemaVersion").fetchall() == [(99,)]
        connection.execute("UPDATE SchemaVersion SET version=1")
        connection.commit()
        connection.execute("ALTER TABLE DeletedMessage ADD COLUMN unknown TEXT")
        run("unavailable")
        assert connection.execute("SELECT count(*) FROM DeletedMessage").fetchone() == (3,)
        assert connection.execute("SELECT unknown FROM DeletedMessage").fetchone() == (None,)
    connection.close()
    damaged = b"Corrupt archive data"
    db.write_bytes(damaged)
    run("unavailable")
    assert db.read_bytes() == damaged
    print("Archive restart, migration, rollback, WAL and cleanup checks passed.")


def main():
    tests = Path(__file__).resolve().parent
    data = tests.parent
    sqlite = data.parent / "libs" / "sqlite"
    database = (data / "jel_database.cpp").read_text(encoding="utf-8")
    source_root = data.parent.parent
    database = (database[:database.index("#include <QFile>")]
                + database[database.index("namespace JelDatabase {"):
                           database.index("void PrepareDatabase()")]
                + database[database.index("template <typename Message>"):])
    database = database.replace("\t\tPrepareDatabase();\n", "")
    database = database.replace('"./tdata/jeldata.db"', '"archive.db"')
    assert "tdata" not in database
    compiler = os.environ.get("CXX") or next(
        (path for name in ("cl", "clang++", "g++")
         if (path := shutil.which(name))), None,
    )
    if not compiler:
        raise RuntimeError("Run in a compiler environment or set CXX.")
    with tempfile.TemporaryDirectory(prefix="jel-archive-test-") as directory:
        out = Path(directory)
        (out / "archive_under_test.h").write_text(database, encoding="utf-8")
        source = tests / "message_archive_test.cpp"
        exe = out / ("test.exe" if os.name == "nt" else "test")
        if Path(compiler).stem.lower() == "cl":
            build = [compiler, "/nologo", "/std:c++20", "/EHsc", "/bigobj",
                     "/permissive-", "/utf-8", f"/I{out}", f"/I{source_root}",
                     f"/Fe{exe}", source, sqlite / "sqlite3.c"]
        else:
            subprocess.run([os.environ.get("CC", "cc"), "-c", sqlite / "sqlite3.c",
                            "-o", "sqlite.o"], check=True, cwd=out)
            build = [compiler, "-std=c++20", "-I", out, "-I", source_root,
                     source, "sqlite.o", "-pthread", "-o", exe]
            if sys.platform != "darwin":
                build.append("-ldl")
        subprocess.run(build, check=True, cwd=out)
        check_archive(exe, out)


if __name__ == "__main__":
    main()
