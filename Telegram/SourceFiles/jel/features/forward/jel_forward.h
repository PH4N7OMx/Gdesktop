// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "api/api_common.h"
#include "data/data_types.h"
#include "history/history.h"
#include "main/main_session.h"
#include "ui/text/text_entity.h"

#include <utility>

namespace JelForward {

bool isForwarding(const Main::Session &session, PeerId id);
void cancelForward(const PeerId &id, const Main::Session &session);
std::pair<QString, QString> stateName(const Main::Session &session, PeerId id);

bool isJelForwardNeeded(const HistoryItemsList &items);
bool isJelForwardNeeded(not_null<HistoryItem*> item);
bool isFullJelForwardNeeded(not_null<HistoryItem*> item);
void forwardMessages(
	not_null<Main::Session*> session,
	const Api::SendAction &action,
	const Data::ResolvedForwardDraft &draft,
	TextWithTags comment = {},
	FnMut<void()> success = nullptr);

} // namespace JelForward
