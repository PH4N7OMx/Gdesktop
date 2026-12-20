// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/jel_settings.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_channel.h"
#include "data/data_changes.h"
#include "data/data_forum.h"
#include "data/data_forum_topic.h"
#include "data/data_session.h"
#include "history/history.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include <algorithm>
#include <limits>
#include <QApplication>

namespace {

constexpr auto kMentionsMutedForever = std::numeric_limits<int>::max();

void refreshMentions(uint64 peerId, bool wasMuted) {
	if (!Core::IsAppLaunched()) {
		return;
	}
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		const auto session = account->maybeSession();
		const auto history = session
			? session->data().historyLoaded(PeerId(peerId))
			: nullptr;
		if (!history) {
			continue;
		}
		if (const auto forum = history->peer->forum()) {
			forum->enumerateTopics([=](not_null<Data::ForumTopic*> topic) {
				topic->refreshMentionsMuted(wasMuted);
				session->changes().topicUpdated(
					topic,
					Data::TopicUpdate::Flag::UnreadMentions);
			});
		} else {
			history->refreshMentionsMuted(wasMuted);
		}
		session->changes().historyUpdated(
			history,
			Data::HistoryUpdate::Flag::UnreadMentions);
	}
	for (const auto widget : QApplication::allWidgets()) {
		widget->update();
	}
}

} // namespace

bool JelSettings::mentionsDisabled(uint64 peerId) const {
	const auto i = _mentionsSettings.find(peerId);
	return i != _mentionsSettings.end()
		&& i->second.mutedUntil > base::unixtime::now();
}

int JelSettings::mentionsMuteUntil(uint64 peerId) const {
	const auto i = _mentionsSettings.find(peerId);
	return (i != _mentionsSettings.end()) ? i->second.mutedUntil : 0;
}

uint64 JelSettings::mentionsSoundId(uint64 peerId) const {
	const auto i = _mentionsSettings.find(peerId);
	return (i != _mentionsSettings.end()) ? i->second.soundId : 0;
}

bool JelSettings::mentionsSoundDisabled(uint64 peerId) const {
	const auto i = _mentionsSettings.find(peerId);
	return (i != _mentionsSettings.end()) && i->second.soundNone;
}

void JelSettings::setMentionsSound(uint64 peerId, uint64 soundId, bool none) {
	auto &settings = _mentionsSettings[peerId];
	const auto newSoundId = none ? uint64(0) : soundId;
	if (settings.soundId == newSoundId && settings.soundNone == none) {
		return;
	}
	settings.soundId = newSoundId;
	settings.soundNone = none;
	save();
}

void JelSettings::setMentionsMutePeriod(uint64 peerId, int period) {
	const auto until = (period > 0)
		? int(std::min(
			int64(kMentionsMutedForever),
			int64(base::unixtime::now()) + period))
		: 0;
	updateMentionsMuteUntil(peerId, until);
}

void JelSettings::disableMentionsForever(uint64 peerId) {
	updateMentionsMuteUntil(peerId, kMentionsMutedForever);
}

void JelSettings::enableMentions(uint64 peerId) {
	updateMentionsMuteUntil(peerId, 0);
}

void JelSettings::updateMentionsMuteUntil(uint64 peerId, int until) {
	if (mentionsMuteUntil(peerId) == until) {
		return;
	}
	const auto wasMuted = mentionsDisabled(peerId);
	_mentionsSettings[peerId].mutedUntil = until;
	if (wasMuted != mentionsDisabled(peerId)) {
		refreshMentions(peerId, wasMuted);
	}
	scheduleMentionsMuteExpiry();
	save();
}

void JelSettings::scheduleMentionsMuteExpiry() {
	_mentionsMuteTimer->cancel();
	const auto now = base::unixtime::now();
	auto next = kMentionsMutedForever;
	for (const auto &[peerId, settings] : _mentionsSettings) {
		if (settings.mutedUntil > 0
			&& settings.mutedUntil < kMentionsMutedForever) {
			next = std::min(next, settings.mutedUntil);
		}
	}
	if (next != kMentionsMutedForever) {
		_mentionsMuteTimer->callOnce(std::clamp(
			(int64(next) - now) * 1000,
			int64(1),
			int64(24 * 60 * 60 * 1000)));
	}
}

void JelSettings::expireMentionsMutes() {
	const auto now = base::unixtime::now();
	auto changed = false;
	for (auto &[peerId, settings] : _mentionsSettings) {
		if (settings.mutedUntil > 0
			&& settings.mutedUntil < kMentionsMutedForever
			&& settings.mutedUntil <= now) {
			settings.mutedUntil = 0;
			refreshMentions(peerId, true);
			changed = true;
		}
	}
	scheduleMentionsMuteExpiry();
	if (changed) {
		save();
	}
}
