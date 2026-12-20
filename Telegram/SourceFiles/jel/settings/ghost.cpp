// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/jel_settings.h"

#include "jel/jel_worker.h"
#include "core/application.h"
#include "main/main_session.h"
#include "rpl/combine.h"
#include "rpl/distinct_until_changed.h"
#include "rpl/flatten_latest.h"
#include "rpl/map.h"
#include "window/window_controller.h"

GhostModeAccountSettings::GhostModeAccountSettings() {
	rpl::combine(
		_sendReadMessages.value(),
		_sendReadMessagesLocked.value(),
		_sendReadStories.value(),
		_sendReadStoriesLocked.value(),
		_sendOnlinePackets.value(),
		_sendOnlinePacketsLocked.value(),
		_sendUploadProgress.value(),
		_sendUploadProgressLocked.value(),
		_sendOfflinePacketAfterOnline.value(),
		_sendOfflinePacketAfterOnlineLocked.value(),
		_storyGhost.value()
	) | rpl::on_next([=](
			bool readMsg, bool readMsgLocked,
			bool readStories, bool readStoriesLocked,
			bool online, bool onlineLocked,
			bool upload, bool uploadLocked,
			bool offline, bool offlineLocked,
			bool storyGhost) {
		_ghostModeActive = storyGhost || ((readMsgLocked || !readMsg)
			&& (readStoriesLocked || !readStories)
			&& (onlineLocked || !online)
			&& (uploadLocked || !upload)
			&& (offlineLocked || offline));
	}, _lifetime);
}

rpl::producer<bool> GhostModeAccountSettings::sendReadMessagesValue() const {
	return rpl::combine(
		_sendReadMessages.value(),
		_sendReadMessagesLocked.value(),
		_storyGhost.value()
	) | rpl::map([=] { return sendReadMessages(); });
}

rpl::producer<bool> GhostModeAccountSettings::sendReadStoriesValue() const {
	return rpl::combine(
		_sendReadStories.value(),
		_sendReadStoriesLocked.value(),
		_storyGhost.value()
	) | rpl::map([=] { return sendReadStories(); });
}

rpl::producer<bool> GhostModeAccountSettings::sendOnlinePacketsValue() const {
	return rpl::combine(
		_sendOnlinePackets.value(),
		_sendOnlinePacketsLocked.value(),
		_storyGhost.value()
	) | rpl::map([=] { return sendOnlinePackets(); });
}

void GhostModeAccountSettings::setSendReadMessages(bool val) {
	if (_sendReadMessages.current() == val) return;
	_sendReadMessages = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendReadStories(bool val) {
	if (_sendReadStories.current() == val) return;
	_sendReadStories = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendOnlinePackets(bool val) {
	if (_sendOnlinePackets.current() == val) return;
	_sendOnlinePackets = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendUploadProgress(bool val) {
	if (_sendUploadProgress.current() == val) return;
	_sendUploadProgress = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendOfflinePacketAfterOnline(bool val) {
	if (_sendOfflinePacketAfterOnline.current() == val) return;
	_sendOfflinePacketAfterOnline = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setMarkReadAfterAction(bool val) {
	if (_markReadAfterAction.current() == val) return;
	_markReadAfterAction = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setUseScheduledMessages(bool val) {
	if (_useScheduledMessages.current() == val) return;
	_useScheduledMessages = val;
	JelSettings::save();
}

bool GhostModeAccountSettings::shouldSendWithoutSound() const {
	switch (_sendWithoutSound.current()) {
	case SendWithoutSoundOption::Never:
		return false;
	case SendWithoutSoundOption::InGhostMode:
		return isGhostModeActive();
	case SendWithoutSoundOption::Always:
		return true;
	}
	Unexpected("Value in GhostModeAccountSettings::shouldSendWithoutSound.");
}

void GhostModeAccountSettings::setSendWithoutSound(
		SendWithoutSoundOption val) {
	if (_sendWithoutSound.current() == val) return;
	_sendWithoutSound = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSuggestGhostModeBeforeViewingStory(bool val) {
	if (_suggestGhostModeBeforeViewingStory.current() == val) return;
	_suggestGhostModeBeforeViewingStory = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setGhostModeEnabled(bool val) {
	if (!_sendReadMessagesLocked.current()) _sendReadMessages = !val;
	if (!_sendReadStoriesLocked.current()) _sendReadStories = !val;
	if (!_sendOnlinePacketsLocked.current()) _sendOnlinePackets = !val;
	if (!_sendUploadProgressLocked.current()) _sendUploadProgress = !val;
	if (!_sendOfflinePacketAfterOnlineLocked.current()) _sendOfflinePacketAfterOnline = val;
	JelSettings::save();

	if (val) {
		if (const auto window = Core::App().activeWindow()) {
			if (const auto session = window->maybeSession()) {
				if (&JelSettings::ghost(session) == this) {
					JelWorker::markAsOnline(session);
				}
			}
		}
	}
}

void GhostModeAccountSettings::setSendReadMessagesLocked(bool val) {
	if (_sendReadMessagesLocked.current() == val) return;
	_sendReadMessagesLocked = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendReadStoriesLocked(bool val) {
	if (_sendReadStoriesLocked.current() == val) return;
	_sendReadStoriesLocked = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendOnlinePacketsLocked(bool val) {
	if (_sendOnlinePacketsLocked.current() == val) return;
	_sendOnlinePacketsLocked = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendUploadProgressLocked(bool val) {
	if (_sendUploadProgressLocked.current() == val) return;
	_sendUploadProgressLocked = val;
	JelSettings::save();
}

void GhostModeAccountSettings::setSendOfflinePacketAfterOnlineLocked(bool val) {
	if (_sendOfflinePacketAfterOnlineLocked.current() == val) return;
	_sendOfflinePacketAfterOnlineLocked = val;
	JelSettings::save();
}

GhostModeAccountSettings &JelSettings::ghost(not_null<Main::Session*> session) {
	return ghost(session->userId().bare);
}

GhostModeAccountSettings &JelSettings::ghost(uint64 userId) {
	auto &settings = getInstance();
	return settings.ghostForId(settings.getOverriddenGhostUserId(userId));
}

GhostModeAccountSettings &JelSettings::ghostForId(uint64 id) {
	auto it = _ghostAccounts.find(id);
	if (it == _ghostAccounts.end()) {
		auto account = std::make_unique<GhostModeAccountSettings>();
		it = _ghostAccounts.emplace(id, std::move(account)).first;
	}

	return *it->second;
}

GhostModeAccountSettings &JelSettings::ghost() {
	if (const auto window = Core::App().activeWindow()) {
		if (const auto session = window->maybeSession()) {
			return ghost(session);
		}
	}
	return ghost(0);
}

rpl::producer<bool> JelSettings::sendReadMessagesValue(
		not_null<Main::Session*> session) {
	const auto id = session->userId().bare;
	return getInstance().useGlobalGhostModeValue(
	) | rpl::map([=](bool) {
		return ghost(id).sendReadMessagesValue();
	}) | rpl::flatten_latest() | rpl::distinct_until_changed();
}

rpl::producer<bool> JelSettings::sendReadStoriesValue(
		not_null<Main::Session*> session) {
	const auto id = session->userId().bare;
	return getInstance().useGlobalGhostModeValue(
	) | rpl::map([=](bool) {
		return ghost(id).sendReadStoriesValue();
	}) | rpl::flatten_latest() | rpl::distinct_until_changed();
}

rpl::producer<bool> JelSettings::sendOnlinePacketsValue(
		not_null<Main::Session*> session) {
	const auto id = session->userId().bare;
	return getInstance().useGlobalGhostModeValue(
	) | rpl::map([=](bool) {
		return ghost(id).sendOnlinePacketsValue();
	}) | rpl::flatten_latest() | rpl::distinct_until_changed();
}

void JelSettings::beginStoryGhost(not_null<Main::Session*> session) {
	const auto id = session->userId().bare;
	if (_storyGhostUserId && _storyGhostUserId != id && !useGlobalGhostMode()) {
		ghost(_storyGhostUserId)._storyGhost = false;
	}
	_storyGhostUserId = id;
	ghost(id)._storyGhost = true;
	JelWorker::markAsOnline(session);
}

void JelSettings::endStoryGhost(Main::Session *session) {
	if (session && _storyGhostUserId == session->userId().bare) {
		ghost(base::take(_storyGhostUserId))._storyGhost = false;
	}
}

void JelSettings::setUseGlobalGhostMode(bool val) {
	if (_useGlobalGhostMode.current() == val) return;
	const auto previous = _storyGhostUserId ? &ghost(_storyGhostUserId) : nullptr;
	if (previous) {
		ghostForId(val ? 0 : _storyGhostUserId)._storyGhost = true;
	}
	_useGlobalGhostMode = val;
	if (previous) {
		previous->_storyGhost = false;
	}
	save();
}
