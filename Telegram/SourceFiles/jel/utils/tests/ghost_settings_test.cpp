#include "jel/libs/json.hpp"
#include "rpl/rpl.h"

#include <cassert>
#include <iostream>

using uint64 = std::uint64_t;
using gsl::not_null;

namespace base {
namespace assertion {
void log(const char *message, const char *, int) {
	std::cerr << message << std::endl;
}
} // namespace assertion
template <typename T>
T take(T &value) {
	return std::exchange(value, T());
}
} // namespace base

namespace Main {
struct Session {
	uint64 bare;
	Session userId() const { return *this; }
};
} // namespace Main

namespace Core {
struct Window {
	Main::Session *maybeSession() const { return nullptr; }
	Window *activeWindow() { return nullptr; }
};
Window App() { return {}; }
} // namespace Core

namespace JelWorker {
void markAsOnline(not_null<Main::Session*>) {
}
} // namespace JelWorker

#include "ghost_under_test.h"

bool JelSettings::save() {
	return true;
}

int main() {
	auto &settings = JelSettings::getInstance();
	auto first = Main::Session{ 1 };
	auto second = Main::Session{ 2 };
	auto lifetime = rpl::lifetime();
	auto reads = std::vector<bool>();
	auto stories = std::vector<bool>();
	auto online = std::vector<bool>();
	auto otherReads = true;
	JelSettings::sendReadMessagesValue(&first) | rpl::on_next([&](bool value) {
		reads.push_back(value);
	}, lifetime);
	JelSettings::sendReadStoriesValue(&first) | rpl::on_next([&](bool value) {
		stories.push_back(value);
	}, lifetime);
	JelSettings::sendOnlinePacketsValue(&first) | rpl::on_next([&](bool value) {
		online.push_back(value);
	}, lifetime);
	JelSettings::sendReadMessagesValue(&second) | rpl::on_next([&](bool value) {
		otherReads = value;
	}, lifetime);
	settings.setUseGlobalGhostMode(false);
	auto &account = JelSettings::ghost(&first);
	account.setSendReadMessages(false);
	account.setSendUploadProgressLocked(true);
	auto stored = nlohmann::json();
	JelSettingsJson::Write(stored, account);
	auto restored = GhostModeAccountSettings();
	JelSettingsJson::Read(stored, restored);
	assert(!restored.sendReadMessages() && restored.sendUploadProgressLocked());
	JelSettingsJson::Read({ { "sendWithoutSound", true } }, restored);
	assert(restored.shouldSendWithoutSound());
	settings.beginStoryGhost(&first);
	assert(account.isGhostModeActive() && account.sendUploadProgress());
	assert(account.sendOfflinePacketAfterOnline() && otherReads);
	auto during = nlohmann::json();
	JelSettingsJson::Write(during, account);
	assert(during == stored);
	settings.endStoryGhost(&second);
	assert(!account.sendReadStories());
	settings.endStoryGhost(&first);
	assert(!account.isGhostModeActive() && !account.sendReadMessages());
	assert((reads == std::vector<bool>{ true, false }));
	assert((stories == std::vector<bool>{ true, false, true }));
	assert(online == stories);
	account.setSendReadMessages(true);
	settings.beginStoryGhost(&first);
	const auto count = reads.size();
	settings.setUseGlobalGhostMode(true);
	assert(!otherReads && reads.size() == count);
	settings.setUseGlobalGhostMode(false);
	assert(otherReads && reads.size() == count);
	account.setSendOnlinePackets(false);
	settings.endStoryGhost(&first);
	assert(!online.back() && reads.back());
	account.setGhostModeEnabled(true);
	assert(!reads.back() && !stories.back() && otherReads);
	assert(account.sendUploadProgress() && account.isGhostModeActive());
	JelSettings::reset();
	assert(reads.back() && stories.back() && online.back());
	JelSettings::ghost(&second).setGhostModeEnabled(true);
	assert(!reads.back() && !otherReads);
	std::cout << "Ghost settings, account switching, locks and temporary story mode passed.\n";
}
