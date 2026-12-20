// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/jel_settings.h"

#include "jel/libs/json_ext.hpp"
#include "jel/settings/settings_file.h"
#include "jel/ui/jel_logo.h"
#include "settings.h"
#include <charconv>
#include <limits>
#include <stdexcept>

using json = nlohmann::json;

NLOHMANN_JSON_SERIALIZE_ENUM(PeerIdDisplay, {
	{PeerIdDisplay::Hidden, 0},
	{PeerIdDisplay::TelegramApi, 1},
	{PeerIdDisplay::BotApi, 2},
})

NLOHMANN_JSON_SERIALIZE_ENUM(ChannelBottomButton, {
	{ChannelBottomButton::Hidden, 0},
	{ChannelBottomButton::MuteUnmute, 1},
	{ChannelBottomButton::DiscussWithFallback, 2},
})

NLOHMANN_JSON_SERIALIZE_ENUM(ContextMenuVisibility, {
	{ContextMenuVisibility::Hidden, 0},
	{ContextMenuVisibility::Visible, 1},
	{ContextMenuVisibility::VisibleWithModifier, 2},
})

NLOHMANN_JSON_SERIALIZE_ENUM(TranslationProvider, {
	{TranslationProvider::Telegram, "telegram"},
	{TranslationProvider::Google, "google"},
	{TranslationProvider::Yandex, "yandex"},
	{TranslationProvider::Native, "native"},
})

NLOHMANN_JSON_SERIALIZE_ENUM(SendWithoutSoundOption, {
	{SendWithoutSoundOption::Never, 0},
	{SendWithoutSoundOption::InGhostMode, 1},
	{SendWithoutSoundOption::Always, 2},
})

namespace {

Jel::Settings::File &SettingsFile() {
	static auto result = Jel::Settings::File(
		cWorkingDir() + u"tdata/jel_settings.json"_q,
		cWorkingDir() + u"tdata/ayu_settings.json"_q);
	return result;
}

uint64 SettingsId(const std::string &key) {
	auto result = uint64();
	const auto end = key.data() + key.size();
	const auto parsed = std::from_chars(key.data(), end, result);
	if (parsed.ec != std::errc() || parsed.ptr != end
		|| (key.size() > 1 && key.front() == '0')) {
		throw std::invalid_argument("Invalid account or peer ID");
	}
	return result;
}

} // namespace

struct JelSettingsJson {
	static void Write(nlohmann::json &j, const GhostModeAccountSettings &s) {
		j = nlohmann::json{
			{"sendReadMessages", s._sendReadMessages.current()},
			{"sendReadStories", s._sendReadStories.current()},
			{"sendOnlinePackets", s._sendOnlinePackets.current()},
			{"sendUploadProgress", s._sendUploadProgress.current()},
			{"sendOfflinePacketAfterOnline", s._sendOfflinePacketAfterOnline.current()},
			{"markReadAfterAction", s._markReadAfterAction.current()},
			{"useScheduledMessages", s._useScheduledMessages.current()},
			{"sendWithoutSound", s._sendWithoutSound.current()},
			{"suggestGhostModeBeforeViewingStory", s._suggestGhostModeBeforeViewingStory.current()},
			{"sendReadMessagesLocked", s._sendReadMessagesLocked.current()},
			{"sendReadStoriesLocked", s._sendReadStoriesLocked.current()},
			{"sendOnlinePacketsLocked", s._sendOnlinePacketsLocked.current()},
			{"sendUploadProgressLocked", s._sendUploadProgressLocked.current()},
			{"sendOfflinePacketAfterOnlineLocked", s._sendOfflinePacketAfterOnlineLocked.current()}
		};
	}

	static void Read(const nlohmann::json &j, GhostModeAccountSettings &s) {
		s._sendReadMessages = j.value("sendReadMessages", true);
		s._sendReadStories = j.value("sendReadStories", true);
		s._sendOnlinePackets = j.value("sendOnlinePackets", true);
		s._sendUploadProgress = j.value("sendUploadProgress", true);
		s._sendOfflinePacketAfterOnline = j.value("sendOfflinePacketAfterOnline", false);
		s._markReadAfterAction = j.value("markReadAfterAction", true);
		s._useScheduledMessages = j.value("useScheduledMessages", false);
		const auto sendWithoutSound = j.find("sendWithoutSound");
		s._sendWithoutSound = (sendWithoutSound == j.end())
			? SendWithoutSoundOption::Never
			: sendWithoutSound->is_boolean()
			? (sendWithoutSound->get<bool>()
				? SendWithoutSoundOption::Always
				: SendWithoutSoundOption::Never)
			: sendWithoutSound->get<SendWithoutSoundOption>();
		s._suggestGhostModeBeforeViewingStory = j.value("suggestGhostModeBeforeViewingStory", true);
		s._sendReadMessagesLocked = j.value("sendReadMessagesLocked", false);
		s._sendReadStoriesLocked = j.value("sendReadStoriesLocked", false);
		s._sendOnlinePacketsLocked = j.value("sendOnlinePacketsLocked", false);
		s._sendUploadProgressLocked = j.value("sendUploadProgressLocked", false);
		s._sendOfflinePacketAfterOnlineLocked = j.value("sendOfflinePacketAfterOnlineLocked", false);
	}

	static void Write(nlohmann::json &j, const MessageShotSettings &s) {
		j = nlohmann::json{
			{"showBackground", s._showBackground.current()},
			{"showDate", s._showDate.current()},
			{"showReactions", s._showReactions.current()},
			{"showHeaderDecorations", s._showHeaderDecorations.current()},
			{"showColorfulReplies", s._showColorfulReplies.current()},
			{"revealSpoilers", s._revealSpoilers.current()},
			{"embeddedThemeType", s._embeddedThemeType.current()},
			{"embeddedThemeAccentColor", s._embeddedThemeAccentColor.current()},
			{"cloudThemeId", s._cloudThemeId.current()},
			{"cloudThemeAccessHash", s._cloudThemeAccessHash.current()},
			{"cloudThemeDocumentId", s._cloudThemeDocumentId.current()},
			{"cloudThemeTitle", s._cloudThemeTitle.current()},
			{"cloudThemeAccountId", s._cloudThemeAccountId.current()},
		};
	}

	static void Read(const nlohmann::json &j, MessageShotSettings &s) {
		s._showBackground = j.value("showBackground", true);
		s._showDate = j.value("showDate", true);
		s._showReactions = j.value("showReactions", true);
		s._showHeaderDecorations = j.value("showHeaderDecorations", true);
		s._showColorfulReplies = j.value("showColorfulReplies", true);
		s._revealSpoilers = j.value("revealSpoilers", false);
		s._embeddedThemeType = j.value("embeddedThemeType", j.value("themeType", -1));
		s._embeddedThemeAccentColor = j.value("embeddedThemeAccentColor", j.value("themeAccentColor", uint32(0)));
		s._cloudThemeId = j.value("cloudThemeId", uint64(0));
		s._cloudThemeAccessHash = j.value("cloudThemeAccessHash", uint64(0));
		s._cloudThemeDocumentId = j.value("cloudThemeDocumentId", uint64(0));
		s._cloudThemeTitle = j.value("cloudThemeTitle", QString());
		s._cloudThemeAccountId = j.value("cloudThemeAccountId", uint64(0));
	}

	static void Write(nlohmann::json &j, const JelSettings &s) {
		auto shot = json();
		Write(shot, s._messageShotSettings);
		auto ghostAccounts = nlohmann::json::object();
		for (const auto &[key, value] : s._ghostAccounts) {
			Write(ghostAccounts[std::to_string(key)], *value);
		}
		auto mentionsSettings = nlohmann::json::object();
		for (const auto &[peerId, settings] : s._mentionsSettings) {
			mentionsSettings[std::to_string(peerId)] = {
				{"soundId", settings.soundId},
				{"mutedUntil", settings.mutedUntil},
				{"soundNone", settings.soundNone},
			};
		}

		j = nlohmann::json{
			{"ghostModeSettings", ghostAccounts},
			{"useGlobalGhostMode", s._useGlobalGhostMode.current()},
			{"streamerModeEnabled", s._streamerModeEnabled.current()},
			{"saveDeletedMessages", s._saveDeletedMessages.current()},
			{"saveMessagesHistory", s._saveMessagesHistory.current()},
			{"keepForbiddenChats", s._keepForbiddenChats.current()},
			{"saveForBots", s._saveForBots.current()},
			{"shadowBanIds", s._shadowBanIds},
			{"filtersEnabled", s._filtersEnabled.current()},
			{"filtersEnabledInChats", s._filtersEnabledInChats.current()},
			{"filtersEnabledInChannels", s._filtersEnabledInChannels.current()},
			{"filtersEnabledInGroups", s._filtersEnabledInGroups.current()},
			{"filtersEnabledInPrivate", s._filtersEnabledInPrivate.current()},
			{"hideFromBlocked", s._hideFromBlocked.current()},
			{"collapseDuplicates", s._collapseDuplicates.current()},
			{"mentionsSettings", mentionsSettings},
			{"semiTransparentDeletedMessages", s._semiTransparentDeletedMessages.current()},
			{"disableAds", s._disableAds.current()},
			{"disableStories", s._disableStories.current()},
			{"disableCustomBackgrounds", s._disableCustomBackgrounds.current()},
			{"hidePremiumStatuses", s._hidePremiumStatuses.current()},
			{"showOnlyAddedEmojisAndStickers", s._showOnlyAddedEmojisAndStickers.current()},
			{"collapseSimilarChannels", s._collapseSimilarChannels.current()},
			{"hideSimilarChannels", s._hideSimilarChannels.current()},
			{"messageBubbleRadius", s._messageBubbleRadius.current()},
			{"disableOpenLinkWarning", s._disableOpenLinkWarning.current()},
			{"wideMultiplier", s._wideMultiplier.current()},
			{"spoofWebviewAsAndroid", s._spoofWebviewAsAndroid.current()},
			{"increaseWebviewHeight", s._increaseWebviewHeight.current()},
			{"increaseWebviewWidth", s._increaseWebviewWidth.current()},
			{"roundedSwitches", s._roundedSwitches.current()},
			{"materialSwitches", s._materialSwitches.current()},
			{"removeMessageTail", s._removeMessageTail.current()},
			{"disableNotificationsDelay", s._disableNotificationsDelay.current()},
			{"localPremium", s._localPremium.current()},
			{"showChannelReactions", s._showChannelReactions.current()},
			{"showGroupReactions", s._showGroupReactions.current()},
			{"showPrivateChatReactions", s._showPrivateChatReactions.current()},
			{"appIcon", s._appIcon.current()},
			{"simpleQuotesAndReplies", s._simpleQuotesAndReplies.current()},
			{"hideFastShare", s._hideFastShare.current()},
			{"replaceBottomInfoWithIcons", s._replaceBottomInfoWithIcons.current()},
			{"deletedMark", s._deletedMark.current()},
			{"editedMark", s._editedMark.current()},
			{"unlimitedRecentStickers", s._unlimitedRecentStickers.current()},
			{"showReactionsPanelInContextMenu", s._showReactionsPanelInContextMenu.current()},
			{"showViewsPanelInContextMenu", s._showViewsPanelInContextMenu.current()},
			{"showHideMessageInContextMenu", s._showHideMessageInContextMenu.current()},
			{"showUserMessagesInContextMenu", s._showUserMessagesInContextMenu.current()},
			{"showMessageDetailsInContextMenu", s._showMessageDetailsInContextMenu.current()},
			{"showRepeatMessageInContextMenu", s._showRepeatMessageInContextMenu.current()},
			{"showAddFilterInContextMenu", s._showAddFilterInContextMenu.current()},
			{"showAttachButtonInMessageField", s._showAttachButtonInMessageField.current()},
			{"showCommandsButtonInMessageField", s._showCommandsButtonInMessageField.current()},
			{"showEmojiButtonInMessageField", s._showEmojiButtonInMessageField.current()},
			{"showMicrophoneButtonInMessageField", s._showMicrophoneButtonInMessageField.current()},
			{"showAutoDeleteButtonInMessageField", s._showAutoDeleteButtonInMessageField.current()},
			{"showGiftButtonInMessageField", s._showGiftButtonInMessageField.current()},
			{"showAiEditorButtonInMessageField", s._showAiEditorButtonInMessageField.current()},
			{"showAttachPopup", s._showAttachPopup.current()},
			{"showEmojiPopup", s._showEmojiPopup.current()},
			{"showMyProfileInDrawer", s._showMyProfileInDrawer.current()},
			{"showBotsInDrawer", s._showBotsInDrawer.current()},
			{"showNewGroupInDrawer", s._showNewGroupInDrawer.current()},
			{"showNewChannelInDrawer", s._showNewChannelInDrawer.current()},
			{"showContactsInDrawer", s._showContactsInDrawer.current()},
			{"showCallsInDrawer", s._showCallsInDrawer.current()},
			{"showSavedMessagesInDrawer", s._showSavedMessagesInDrawer.current()},
			{"showLReadToggleInDrawer", s._showLReadToggleInDrawer.current()},
			{"showSReadToggleInDrawer", s._showSReadToggleInDrawer.current()},
			{"showNightModeToggleInDrawer", s._showNightModeToggleInDrawer.current()},
			{"showGhostToggleInDrawer", s._showGhostToggleInDrawer.current()},
			{"showStreamerToggleInDrawer", s._showStreamerToggleInDrawer.current()},
			{"showGhostToggleInTray", s._showGhostToggleInTray.current()},
			{"showStreamerToggleInTray", s._showStreamerToggleInTray.current()},
			{"monoFont", s._monoFont.current()},
			{"hideNotificationCounters", s._hideNotificationCounters.current()},
			{"hideNotificationBadge", s._hideNotificationBadge.current()},
			{"hideAllChatsFolder", s._hideAllChatsFolder.current()},
			{"channelBottomButton", s._channelBottomButton.current()},
			{"quickAdminShortcuts", s._quickAdminShortcuts.current()},
			{"disableGreetingSticker", s._disableGreetingSticker.current()},
			{"showPeerId", s._showPeerId.current()},
			{"showMessageSeconds", s._showMessageSeconds.current()},
			{"showMessageShot", s._showMessageShot.current()},
			{"filterZalgo", s._filterZalgo.current()},
			{"stickerConfirmation", s._stickerConfirmation.current()},
			{"gifConfirmation", s._gifConfirmation.current()},
			{"voiceConfirmation", s._voiceConfirmation.current()},
			{"roundConfirmation", s._roundConfirmation.current()},
			{"translationProvider", s._translationProvider.current()},
			{"improveLinkPreviews", s._improveLinkPreviews.current()},
			{"crashReporting", s._crashReporting.current()},
			{"avatarCorners", s._avatarCorners.current()},
			{"singleCornerRadius", s._singleCornerRadius.current()},
			{"streamerMode", s._streamerMode.current()},
			{"loadBlockedAvatars", s._loadBlockedAvatars.current()},
			{"channelPromoShown", s._channelPromoShown.current()},
			{"messageShotSettings", shot}
		};
	}

	static void Read(const nlohmann::json &j, JelSettings &s) {
		JelSettings defaults;

		for (const auto key : { "ghostModeSettings", "messageShotSettings", "mentionsSettings" }) {
			if (j.contains(key) && !j[key].is_object()) {
				throw std::invalid_argument(key);
			}
		}
		if (j.contains("ghostModeSettings")) {
			s._ghostAccounts.clear();
			for (auto &[key, value] : j["ghostModeSettings"].items()) {
				auto account = std::make_unique<GhostModeAccountSettings>();
				Read(value, *account);
				s._ghostAccounts[SettingsId(key)] = std::move(account);
			}
		}

		s._useGlobalGhostMode = j.value("useGlobalGhostMode", defaults._useGlobalGhostMode.current());
		s._streamerModeEnabled = j.value("streamerModeEnabled", defaults._streamerModeEnabled.current());
		s._saveDeletedMessages = j.value("saveDeletedMessages", defaults._saveDeletedMessages.current());
		s._saveMessagesHistory = j.value("saveMessagesHistory", defaults._saveMessagesHistory.current());
		s._keepForbiddenChats = j.value("keepForbiddenChats", defaults._keepForbiddenChats.current());
		s._saveForBots = j.value("saveForBots", defaults._saveForBots.current());
		s._shadowBanIds = j.value("shadowBanIds", defaults._shadowBanIds);
		s._filtersEnabled = j.value("filtersEnabled", defaults._filtersEnabled.current());
		s._filtersEnabledInChats = j.value("filtersEnabledInChats", defaults._filtersEnabledInChats.current());
		s._filtersEnabledInChannels = j.value("filtersEnabledInChannels", defaults._filtersEnabledInChannels.current());
		s._filtersEnabledInGroups = j.value("filtersEnabledInGroups", j.value("filtersEnabledInChats", defaults._filtersEnabledInGroups.current()));
		s._filtersEnabledInPrivate = j.value("filtersEnabledInPrivate", j.value("filtersEnabledInChats", defaults._filtersEnabledInPrivate.current()));
		s._hideFromBlocked = j.value("hideFromBlocked", defaults._hideFromBlocked.current());
		s._collapseDuplicates = j.value("collapseDuplicates", defaults._collapseDuplicates.current());
		s._mentionsSettings.clear();
		if (j.contains("mentionsSettings") && j["mentionsSettings"].is_object()) {
			for (auto &[key, value] : j["mentionsSettings"].items()) {
				s._mentionsSettings.emplace(SettingsId(key), MentionsSettings{
					.soundId = value.value("soundId", uint64(0)),
					.mutedUntil = value.value("mutedUntil", 0),
					.soundNone = value.value("soundNone", false),
				});
			}
		} else {
			const auto disabledMentionsIds = j.value(
				"disabledMentionsIds",
				std::unordered_set<uint64>());
			for (const auto peerId : disabledMentionsIds) {
				s._mentionsSettings.emplace(peerId, MentionsSettings{
					.mutedUntil = std::numeric_limits<int>::max(),
				});
			}
		}
		s._semiTransparentDeletedMessages = j.value("semiTransparentDeletedMessages", defaults._semiTransparentDeletedMessages.current());
		s._disableAds = j.value("disableAds", defaults._disableAds.current());
		s._disableStories = j.value("disableStories", defaults._disableStories.current());
		s._disableCustomBackgrounds = j.value("disableCustomBackgrounds", defaults._disableCustomBackgrounds.current());
		s._hidePremiumStatuses = j.value("hidePremiumStatuses", defaults._hidePremiumStatuses.current());
		s._showOnlyAddedEmojisAndStickers = j.value("showOnlyAddedEmojisAndStickers", defaults._showOnlyAddedEmojisAndStickers.current());
		s._collapseSimilarChannels = j.value("collapseSimilarChannels", defaults._collapseSimilarChannels.current());
		s._hideSimilarChannels = j.value("hideSimilarChannels", defaults._hideSimilarChannels.current());
		s._messageBubbleRadius = j.value("messageBubbleRadius", defaults._messageBubbleRadius.current());
		s._disableOpenLinkWarning = j.value("disableOpenLinkWarning", defaults._disableOpenLinkWarning.current());
		s._wideMultiplier = j.value("wideMultiplier", defaults._wideMultiplier.current());
		s._spoofWebviewAsAndroid = j.value("spoofWebviewAsAndroid", defaults._spoofWebviewAsAndroid.current());
		s._increaseWebviewHeight = j.value("increaseWebviewHeight", defaults._increaseWebviewHeight.current());
		s._increaseWebviewWidth = j.value("increaseWebviewWidth", defaults._increaseWebviewWidth.current());
		s._roundedSwitches = j.value("roundedSwitches", defaults._roundedSwitches.current());
		s._materialSwitches = j.value("materialSwitches", defaults._materialSwitches.current());
		s._removeMessageTail = j.value("removeMessageTail", defaults._removeMessageTail.current());
		s._disableNotificationsDelay = j.value("disableNotificationsDelay", defaults._disableNotificationsDelay.current());
		s._localPremium = j.value("localPremium", defaults._localPremium.current());
		s._showChannelReactions = j.value("showChannelReactions", defaults._showChannelReactions.current());
		s._showGroupReactions = j.value("showGroupReactions", defaults._showGroupReactions.current());
		s._showPrivateChatReactions = j.value("showPrivateChatReactions", defaults._showPrivateChatReactions.current());
		s._appIcon = j.value("appIcon", defaults._appIcon.current());
		if (s._appIcon.current() != JelAssets::DEFAULT_ICON
			&& s._appIcon.current() != JelAssets::ALT_ICON) {
			s._appIcon = JelAssets::DEFAULT_ICON;
		}
		s._simpleQuotesAndReplies = j.value("simpleQuotesAndReplies", defaults._simpleQuotesAndReplies.current());
		s._hideFastShare = j.value("hideFastShare", defaults._hideFastShare.current());
		s._replaceBottomInfoWithIcons = j.value("replaceBottomInfoWithIcons", defaults._replaceBottomInfoWithIcons.current());
		s._deletedMark = j.value("deletedMark", defaults._deletedMark.current());
		s._editedMark = j.value("editedMark", defaults._editedMark.current());
		s._unlimitedRecentStickers = j.value("unlimitedRecentStickers", defaults._unlimitedRecentStickers.current());
		s._showReactionsPanelInContextMenu = j.value("showReactionsPanelInContextMenu", defaults._showReactionsPanelInContextMenu.current());
		s._showViewsPanelInContextMenu = j.value("showViewsPanelInContextMenu", defaults._showViewsPanelInContextMenu.current());
		s._showHideMessageInContextMenu = j.value("showHideMessageInContextMenu", defaults._showHideMessageInContextMenu.current());
		s._showUserMessagesInContextMenu = j.value("showUserMessagesInContextMenu", defaults._showUserMessagesInContextMenu.current());
		s._showMessageDetailsInContextMenu = j.value("showMessageDetailsInContextMenu", defaults._showMessageDetailsInContextMenu.current());
		s._showRepeatMessageInContextMenu = j.value("showRepeatMessageInContextMenu", defaults._showRepeatMessageInContextMenu.current());
		s._showAddFilterInContextMenu = j.value("showAddFilterInContextMenu", defaults._showAddFilterInContextMenu.current());
		s._showAttachButtonInMessageField = j.value("showAttachButtonInMessageField", defaults._showAttachButtonInMessageField.current());
		s._showCommandsButtonInMessageField = j.value("showCommandsButtonInMessageField", defaults._showCommandsButtonInMessageField.current());
		s._showEmojiButtonInMessageField = j.value("showEmojiButtonInMessageField", defaults._showEmojiButtonInMessageField.current());
		s._showMicrophoneButtonInMessageField = j.value("showMicrophoneButtonInMessageField", defaults._showMicrophoneButtonInMessageField.current());
		s._showAutoDeleteButtonInMessageField = j.value("showAutoDeleteButtonInMessageField", defaults._showAutoDeleteButtonInMessageField.current());
		s._showGiftButtonInMessageField = j.value("showGiftButtonInMessageField", defaults._showGiftButtonInMessageField.current());
		s._showAiEditorButtonInMessageField = j.value("showAiEditorButtonInMessageField", defaults._showAiEditorButtonInMessageField.current());
		s._showAttachPopup = j.value("showAttachPopup", defaults._showAttachPopup.current());
		s._showEmojiPopup = j.value("showEmojiPopup", defaults._showEmojiPopup.current());
		s._showMyProfileInDrawer = j.value("showMyProfileInDrawer", defaults._showMyProfileInDrawer.current());
		s._showBotsInDrawer = j.value("showBotsInDrawer", defaults._showBotsInDrawer.current());
		s._showNewGroupInDrawer = j.value("showNewGroupInDrawer", defaults._showNewGroupInDrawer.current());
		s._showNewChannelInDrawer = j.value("showNewChannelInDrawer", defaults._showNewChannelInDrawer.current());
		s._showContactsInDrawer = j.value("showContactsInDrawer", defaults._showContactsInDrawer.current());
		s._showCallsInDrawer = j.value("showCallsInDrawer", defaults._showCallsInDrawer.current());
		s._showSavedMessagesInDrawer = j.value("showSavedMessagesInDrawer", defaults._showSavedMessagesInDrawer.current());
		s._showLReadToggleInDrawer = j.value("showLReadToggleInDrawer", defaults._showLReadToggleInDrawer.current());
		s._showSReadToggleInDrawer = j.value("showSReadToggleInDrawer", defaults._showSReadToggleInDrawer.current());
		s._showNightModeToggleInDrawer = j.value("showNightModeToggleInDrawer", defaults._showNightModeToggleInDrawer.current());
		s._showGhostToggleInDrawer = j.value("showGhostToggleInDrawer", defaults._showGhostToggleInDrawer.current());
		s._showStreamerToggleInDrawer = j.value("showStreamerToggleInDrawer", defaults._showStreamerToggleInDrawer.current());
		s._showGhostToggleInTray = j.value("showGhostToggleInTray", defaults._showGhostToggleInTray.current());
		s._showStreamerToggleInTray = j.value("showStreamerToggleInTray", defaults._showStreamerToggleInTray.current());
		s._monoFont = j.value("monoFont", defaults._monoFont.current());
		s._hideNotificationCounters = j.value("hideNotificationCounters", defaults._hideNotificationCounters.current());
		s._hideNotificationBadge = j.value("hideNotificationBadge", defaults._hideNotificationBadge.current());
		s._hideAllChatsFolder = j.value("hideAllChatsFolder", defaults._hideAllChatsFolder.current());
		s._channelBottomButton = j.value("channelBottomButton", defaults._channelBottomButton.current());
		s._quickAdminShortcuts = j.value("quickAdminShortcuts", defaults._quickAdminShortcuts.current());
		s._disableGreetingSticker = j.value("disableGreetingSticker", defaults._disableGreetingSticker.current());
		s._showPeerId = j.value("showPeerId", defaults._showPeerId.current());
		s._showMessageSeconds = j.value("showMessageSeconds", defaults._showMessageSeconds.current());
		s._showMessageShot = j.value("showMessageShot", defaults._showMessageShot.current());
		s._filterZalgo = j.value("filterZalgo", defaults._filterZalgo.current());
		s._stickerConfirmation = j.value("stickerConfirmation", defaults._stickerConfirmation.current());
		s._gifConfirmation = j.value("gifConfirmation", defaults._gifConfirmation.current());
		s._voiceConfirmation = j.value("voiceConfirmation", defaults._voiceConfirmation.current());
		s._roundConfirmation = j.value("roundConfirmation", defaults._roundConfirmation.current());
		s._translationProvider = j.value("translationProvider", defaults._translationProvider.current());
		s._improveLinkPreviews = j.value("improveLinkPreviews", defaults._improveLinkPreviews.current());
		s._crashReporting = j.value("crashReporting", defaults._crashReporting.current());
		s._avatarCorners = j.value("avatarCorners", defaults._avatarCorners.current());
		s._singleCornerRadius = j.value("singleCornerRadius", defaults._singleCornerRadius.current());
		s._streamerMode = j.value("streamerMode", defaults._streamerMode.current());
		s._loadBlockedAvatars = j.value("loadBlockedAvatars", defaults._loadBlockedAvatars.current());
		s._channelPromoShown = j.value("channelPromoShown", defaults._channelPromoShown.current());

		if (j.contains("messageShotSettings") && j["messageShotSettings"].is_object()) {
			Read(j["messageShotSettings"], s._messageShotSettings);
		}
	}
};

void JelSettings::load() {
	auto &settings = getInstance();
	const auto result = SettingsFile().load([&](const QByteArray &bytes) {
		try {
			auto p = json::parse(bytes.constData(), bytes.constData() + bytes.size());
			if (!p.is_object()) {
				return false;
			}
			if (!p.contains("ghostModeSettings")) {
				p["ghostModeSettings"] = json::object({ { "0", p } });
				p["useGlobalGhostMode"] = true;
			}
			auto parsed = JelSettings();
			JelSettingsJson::Read(p, parsed);
			settings = std::move(parsed);
			return true;
		} catch (const std::exception &) {
			return false;
		}
	});
	if (result == Jel::Settings::File::Result::RestoreFailed) {
		LOG(("GummyGramSettings: loaded fallback, could not restore primary"));
	} else if (result == Jel::Settings::File::Result::Damaged) {
		LOG(("GummyGramSettings: no readable settings, using defaults"));
	}
	settings.validate();
	settings.scheduleMentionsMuteExpiry();
}

bool JelSettings::save() {
	try {
		auto data = json();
		JelSettingsJson::Write(data, getInstance());
		if (SettingsFile().save(QByteArray::fromStdString(data.dump(4)))) {
			return true;
		}
		LOG(("GummyGramSettings: could not save settings or backup"));
	} catch (const std::exception &) {
		LOG(("GummyGramSettings: could not serialize settings"));
	}
	return false;
}

bool JelSettings::reset() {
	auto &settings = getInstance();
	if (const auto id = settings._storyGhostUserId
		; id && !settings.useGlobalGhostMode()) {
		settings.ghostForId(0)._storyGhost = true;
		settings.ghostForId(id)._storyGhost = false;
	}
	settings._useGlobalGhostMode = true;
	auto defaults = JelSettings();
	for (const auto &[id, account] : settings._ghostAccounts) {
		JelSettingsJson::Read(nlohmann::json::object(), *account);
	}
	// Keep live sessions subscribed to their original settings objects.
	defaults._ghostAccounts = std::move(settings._ghostAccounts);
	defaults._storyGhostUserId = settings._storyGhostUserId;
	settings = std::move(defaults);
	return save();
}
