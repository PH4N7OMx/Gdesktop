import os
import shutil
import subprocess
import tempfile
from pathlib import Path


def section(text, start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


def main():
    tests = Path(__file__).resolve().parent
    jel = tests.parents[1]
    telegram = jel.parents[1]
    header = (jel / "jel_settings.h").read_text(encoding="utf-8")
    source = (jel / "jel_settings.cpp").read_text(encoding="utf-8")
    ghost = (jel / "settings/ghost.h").read_text(encoding="utf-8")
    implementation = (jel / "settings/ghost.cpp").read_text(encoding="utf-8")
    codec = (jel / "settings/serialization.cpp").read_text(encoding="utf-8")
    model = (
        ghost[ghost.index("enum class SendWithoutSoundOption"):]
        + section(codec, "NLOHMANN_JSON_SERIALIZE_ENUM(SendWithoutSoundOption", "namespace {")
        + section(codec, "struct JelSettingsJson {", "static void Write(nlohmann::json &j, const MessageShotSettings")
        + "};\n"
        + "class JelSettings {\npublic:\n"
        + section(header, "static JelSettings &getInstance()", "\n\t[[nodiscard]] MessageShotSettings &")
        + section(header, "rpl::producer<bool> useGlobalGhostModeValue()", "\n")
        + section(header, "uint64 getOverriddenGhostUserId", "\n\n")
        + "\n" + section(header, "rpl::variable<bool> _useGlobalGhostMode", "_ghostAccounts;")
        + "_ghostAccounts;\n};\n"
        + implementation[implementation.index("GhostModeAccountSettings::GhostModeAccountSettings()"):]
        + section(source, "JelSettings &JelSettings::getInstance()", "void JelSettings::validate()")
        + codec[codec.index("bool JelSettings::reset()"):]
    )
    compiler = os.environ.get("CXX") or shutil.which("cl") or "c++"
    includes = [telegram / p for p in (
        "lib_rpl", "lib_base", "ThirdParty/GSL/include", "SourceFiles")]
    with tempfile.TemporaryDirectory(prefix="jel-ghost-") as directory:
        out = Path(directory)
        (out / "ghost_under_test.h").write_text(model, encoding="utf-8")
        exe = out / ("test.exe" if os.name == "nt" else "test")
        includes.append(out)
        if Path(compiler).stem.lower() == "cl":
            flags = ["/nologo", "/std:c++20", "/EHsc", "/bigobj",
                     f"/Fe{exe}", *(f"/I{path}" for path in includes)]
        else:
            flags = ["-std=c++20", "-o", str(exe), *(f"-I{path}" for path in includes)]
        subprocess.run([compiler, *flags, str(tests / "ghost_settings_test.cpp")],
                       cwd=out, check=True)
        subprocess.run([str(exe)], cwd=out, check=True)


if __name__ == "__main__":
    main()
