#include "jel/libs/json_ext.hpp"
#include "jel/settings/settings_file.h"
#include "rpl/rpl.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int64 = std::int64_t;
using gsl::not_null;

class QImage;
#include "jel/ui/jel_logo.h"

QString operator""_q(const char16_t *text, std::size_t length) {
	return QString::fromUtf16(text, length);
}

namespace base {
struct Timer {};
namespace assertion {
void log(const char *message, const char *, int) {
	std::puts(message);
}
} // namespace assertion
} // namespace base

QString cWorkingDir() {
	static const auto temp = QTemporaryDir();
	if (!temp.isValid()) {
		std::abort();
	}
	return temp.path() + '/';
}

void Check(bool value) {
	if (!value) {
		std::abort();
	}
}

#define LOG(message) std::puts(message)
#include "settings_under_test.h"

JelSettings::JelSettings() = default;
void JelSettings::validate() {
}
void JelSettings::scheduleMentionsMuteExpiry() {
}

int main() {
	const auto dir = cWorkingDir() + "tdata/";
	Check(QDir().mkpath(dir));
	const auto write = [&](QString name, QByteArray data) {
		auto file = QFile(dir + name);
		Check(file.open(QIODevice::WriteOnly));
		Check(file.write(data) == data.size());
	};
	write("ayu_settings.json", R"({"sendReadMessages":false,"sendWithoutSound":true})");
	JelSettings::load();
	Check(!JelSettings::ghost(uint64(1)).sendReadMessages());
	Check(JelSettings::ghost(uint64(2)).sendWithoutSound() == SendWithoutSoundOption::Always);
	auto &settings = JelSettings::getInstance();
	write("jel_settings.json", R"({"useGlobalGhostMode":false,
		"ghostModeSettings":{"1":{"sendReadMessages":false},"2":{"sendReadMessages":true}},
		"messageShotSettings":{"showDate":false,"revealSpoilers":true,"themeType":2,"cloudThemeTitle":"Test"},
		"translationProvider":"google","saveDeletedMessages":false,"filtersEnabled":true})");
	JelSettings::load();
	Check(!JelSettings::ghost(uint64(1)).sendReadMessages());
	Check(JelSettings::ghost(uint64(2)).sendReadMessages());
	Check(settings.messageShotSettings().embeddedThemeType() == 2);
	Check(settings.messageShotSettings().cloudThemeTitle() == "Test");
	Check(settings.translationProvider() == TranslationProvider::Google);
	Check(!settings.saveDeletedMessages() && settings.filtersEnabled());
	auto before = json();
	JelSettingsJson::Write(before, settings);
	Check(JelSettings::save());
	JelSettings::load();
	auto after = json();
	JelSettingsJson::Write(after, settings);
	Check(before == after);
	write("jel_settings.json", R"({"ghostModeSettings":{"123x":{}}})");
	JelSettings::load();
	Check(!settings.useGlobalGhostMode() && !settings.messageShotSettings().showDate());
	Check(settings.messageShotSettings().revealSpoilers());
	write("jel_settings.json", R"({"messageShotSettings":"invalid"})");
	JelSettings::load();
	Check(!settings.useGlobalGhostMode() && !settings.saveDeletedMessages());
	Check(JelSettings::reset());
	JelSettings::load();
	Check(settings.useGlobalGhostMode() && settings.messageShotSettings().showDate());
	Check(!settings.messageShotSettings().revealSpoilers());
	std::puts("Settings codec, per-account upgrade, round trip and reset passed.");
}
