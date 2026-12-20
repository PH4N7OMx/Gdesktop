// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/jel_settings.h"

#include "jel/features/filters/filters_cache_controller.h"
#include "jel/features/filters/filters_controller.h"

void JelSettings::addShadowBan(int64 id) {
	if (_shadowBanIds.insert(id).second) {
		FiltersCacheController::rebuildCache();
		FiltersCacheController::fireUpdate();
		save();
	}
}

void JelSettings::removeShadowBan(int64 id) {
	if (_shadowBanIds.erase(id) > 0) {
		FiltersCacheController::rebuildCache();
		FiltersCacheController::fireUpdate();
		save();
	}
}

void JelSettings::setSaveDeletedMessages(bool val) {
	if (_saveDeletedMessages.current() == val) return;
	_saveDeletedMessages = val;
	save();
}

void JelSettings::setSaveMessagesHistory(bool val) {
	if (_saveMessagesHistory.current() == val) return;
	_saveMessagesHistory = val;
	save();
}

void JelSettings::setKeepForbiddenChats(bool val) {
	if (_keepForbiddenChats.current() == val) return;
	_keepForbiddenChats = val;
	save();
}

void JelSettings::setSaveForBots(bool val) {
	if (_saveForBots.current() == val) return;
	_saveForBots = val;
	save();
}

void JelSettings::setFiltersEnabled(bool val) {
	if (_filtersEnabled.current() == val) return;
	_filtersEnabled = val;
	save();
}

void JelSettings::setFiltersEnabledInChats(bool val) {
	if (_filtersEnabledInChats.current() == val) return;
	_filtersEnabledInChats = val;
	save();
}

void JelSettings::setFiltersEnabledInChannels(bool val) {
	if (_filtersEnabledInChannels.current() == val) return;
	_filtersEnabledInChannels = val;
	repaintApp();
	save();
}

void JelSettings::setFiltersEnabledInGroups(bool val) {
	if (_filtersEnabledInGroups.current() == val) return;
	_filtersEnabledInGroups = val;
	_filtersEnabledInChats = val;
	repaintApp();
	save();
}

void JelSettings::setFiltersEnabledInPrivate(bool val) {
	if (_filtersEnabledInPrivate.current() == val) return;
	_filtersEnabledInPrivate = val;
	repaintApp();
	save();
}

void JelSettings::setHideFromBlocked(bool val) {
	if (_hideFromBlocked.current() == val) return;
	_hideFromBlocked = val;
	save();
}

void JelSettings::setSemiTransparentDeletedMessages(bool val) {
	if (_semiTransparentDeletedMessages.current() == val) return;
	_semiTransparentDeletedMessages = val;
	save();
}

void JelSettings::setDeletedMark(const QString &val) {
	if (_deletedMark.current() == val) return;
	_deletedMark = val;
	save();
}

void JelSettings::setEditedMark(const QString &val) {
	if (_editedMark.current() == val) return;
	_editedMark = val;
	save();
}

void JelSettings::setCollapseDuplicates(bool val) {
	if (_collapseDuplicates.current() == val) return;
	_collapseDuplicates = val;
	FiltersController::clearExpandedDuplicateGroups();
	FiltersCacheController::fireUpdate();
	repaintApp();
	save();
}
