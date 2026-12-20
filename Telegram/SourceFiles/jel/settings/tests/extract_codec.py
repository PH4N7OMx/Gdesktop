import sys
from pathlib import Path


def section(path, start, end=None):
    source = (Path(__file__).resolve().parents[2] / path).read_text(encoding="utf-8")
    first = source.index(start)
    return source[first:source.index(end, first) if end else None]


Path(sys.argv[1]).write_text("\n".join((
    section("settings/ghost.h", "enum class SendWithoutSoundOption"),
    section("settings/message_shot.h", "class MessageShotSettings"),
    section("jel_settings.h", "namespace Main {"),
    section("settings/ghost.cpp", "GhostModeAccountSettings::GhostModeAccountSettings()",
            "rpl::producer<bool> GhostModeAccountSettings::sendReadMessagesValue()"),
    section("settings/ghost.cpp", "GhostModeAccountSettings &JelSettings::ghost(uint64",
            "GhostModeAccountSettings &JelSettings::ghost()"),
    section("jel_settings.cpp", "JelSettings &JelSettings::getInstance()",
            "void JelSettings::validate()"),
    section("settings/serialization.cpp", "using json ="),
)), encoding="utf-8")
