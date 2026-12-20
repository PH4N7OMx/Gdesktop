// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include "api/api_common.h"
#include "ui/text/text_entity.h"

class HistoryItem;
namespace Main {
class Session;
} // namespace Main

TextWithTags extractText(not_null<HistoryItem*> item);

bool prependPseudoReply(Api::MessageToSend &message);
bool prependPseudoReply(
	not_null<Main::Session*> session,
	not_null<History*> history,
	TextWithTags &caption,
	FullReplyTo &replyTo);
