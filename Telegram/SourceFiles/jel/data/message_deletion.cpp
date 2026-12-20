// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/data/message_deletion.h"

#include "jel/jel_settings.h"
#include "jel/jel_state.h"
#include "jel/data/messages_storage.h"
#include "jel/features/filters/filters_controller.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"

bool isMessageHidden(const not_null<HistoryItem*> item) {
	if (JelState::isHidden(item)) {
		return true;
	}

	return FiltersController::filtered(item);
}

bool isMessageSavable(not_null<const HistoryItem*> item) {
	const auto &settings = JelSettings::getInstance();

	if (!settings.saveDeletedMessages()) {
		return false;
	}

	if (const auto possiblyBot = item->history()->peer->asUser()) {
		return !possiblyBot->isBot() || settings.saveForBots();
	}
	return true;
}

void processMessageDelete(not_null<HistoryItem*> item) {
	if (!isMessageSavable(item)) {
		item->destroy();
	} else {
		if (item->ttlDestroyAt() > 0) {
			item->applyTTL(0);
		}
		if (!item->isDeleted()) {
			JelMessages::addDeletedMessage(item);
			item->setDeleted();
		}
	}
}
