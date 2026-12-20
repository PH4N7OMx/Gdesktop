// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/ui/message_history/history_item.h"

#include "history/history_item.h"
#include "jel/data/entities.h"
#include "jel/ui/message_history/history_inner.h"
#include "jel/utils/jel_mapper.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/click_handler_types.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_file_origin.h"
#include "data/data_forum_topic.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/view/history_view_element.h"
#include "ui/basic_click_handlers.h"
#include "ui/text/text_utilities.h"

#include <array>
#include <utility>

namespace MessageHistory {
namespace {

constexpr auto kMessageFlagIsPost = 0x00004000;

[[nodiscard]] PeerData *ResolveSender(
		not_null<History*> history,
		const JelMessageBase &message) {
	const auto storedId = uint64(message.fromId);
	if (storedId & (UserId::kReservedBit << 48)) {
		return history->owner().peerLoaded(DeserializePeerId(storedId));
	}
	if ((message.flags & kMessageFlagIsPost)
		&& history->peer->isChannel()
		&& (history->peer->id.value & PeerId::kChatTypeMask) == storedId) {
		return history->peer;
	}
	const auto candidates = std::array<PeerData*, 3>{
		history->owner().userLoaded(UserId(storedId)),
		history->owner().channelLoaded(ChannelId(storedId)),
		history->owner().chatLoaded(ChatId(storedId)),
	};
	auto result = static_cast<PeerData*>(nullptr);
	for (const auto peer : candidates) {
		if (peer) {
			if (result) {
				return nullptr;
			}
			result = peer;
		}
	}
	return result;
}

} // namespace

OwnedItem::OwnedItem(std::nullptr_t) {
}

OwnedItem::OwnedItem(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<HistoryItem*> data)
	: _data(data), _view(_data->createView(delegate)) {
}

OwnedItem::OwnedItem(OwnedItem &&other)
: _data(base::take(other._data))
, _view(base::take(other._view))
, _sentDate(other._sentDate) {
}

OwnedItem &OwnedItem::operator=(OwnedItem &&other) {
	std::swap(_data, other._data);
	std::swap(_view, other._view);
	std::swap(_sentDate, other._sentDate);
	return *this;
}

OwnedItem::~OwnedItem() {
	clearView();
	if (_data) {
		_data->destroy();
	}
}

void OwnedItem::refreshView(
	not_null<HistoryView::ElementDelegate*> delegate) {
	_view = _data->createView(delegate);
}

void OwnedItem::clearView() {
	_view = nullptr;
}

void GenerateItems(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<History*> history,
	const JelMessageBase &message,
	Fn<void(OwnedItem item, TimeId sentDate, MsgId)> callback) {
	const auto from = ResolveSender(history, message);
	auto flags = MessageFlags(MessageFlag::AdminLogEntry);
	if (from) {
		flags |= MessageFlag::HasFromId;
	}
	if (!from || !message.postAuthor.empty()) {
		flags |= MessageFlag::HasPostAuthor;
	}
	const auto item = JelMapper::restoreContent(history, {
		.id = history->nextNonHistoryEntryId(),
		.flags = flags,
		.from = from ? from->id : 0,
		.date = message.entityCreateDate,
		.postAuthor = !message.postAuthor.empty()
			? QString::fromStdString(message.postAuthor)
			: from
			? QString()
			: u"unknown user: %1"_q.arg(uint64(message.fromId) & PeerId::kChatTypeMask),
	}, message);
	callback(OwnedItem(delegate, item), message.date, MsgId(message.messageId));
}

} // namespace MessageHistory
