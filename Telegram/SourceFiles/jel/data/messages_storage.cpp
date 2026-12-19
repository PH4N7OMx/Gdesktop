// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/data/messages_storage.h"

#include "jel/data/jel_database.h"
#include "jel/features/filters/filters_controller.h"
#include "jel/jel_settings.h"
#include "jel/utils/jel_mapper.h"
#include "jel/utils/telegram_helpers.h"
#include "api/api_text_entities.h"
#include "base/unixtime.h"
#include "data/data_document.h"
#include "data/data_forum_topic.h"
#include "data/data_photo.h"
#include "data/data_poll.h"
#include "data/data_session.h"
#include "data/data_todo_list.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_item_edition.h"
#include "iv/iv_rich_page.h"
#include "main/main_session.h"

namespace JelMessages {
namespace {

[[nodiscard]] bool pollChanged(
		not_null<HistoryItem*> item,
		const MTPDpoll &next) {
	const auto media = item->media();
	const auto poll = media ? media->poll() : nullptr;
	const auto session = &item->history()->session();
	const auto &answers = next.vanswers().v;
	const auto count = std::min(int(answers.size()), PollData::kMaxOptions);
	if (!poll || poll->id != next.vid().v
		|| poll->question != Api::ParseTextWithEntities(session, next.vquestion())
		|| int(poll->answers.size()) != count) {
		return true;
	}
	for (auto i = 0; i != count; ++i) {
		const auto text = answers[i].match([&](const auto &answer) {
			return Api::ParseTextWithEntities(session, answer.vtext());
		});
		if (poll->answers[i].text != text) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] bool mediaChanged(
		not_null<HistoryItem*> item,
		const MTPMessageMedia *next) {
	const auto old = item->media();
	if (!next || next->type() == mtpc_messageMediaEmpty) {
		return old && !old->webpage();
	} else if (!old) {
		return next->type() != mtpc_messageMediaWebPage;
	}
	const auto session = &item->history()->session();
	return next->match([&](const MTPDmessageMediaPhoto &data) {
		const auto photo = data.vphoto();
		return !old->photo() || !photo || photo->type() != mtpc_photo
			|| old->photo()->id != photo->c_photo().vid().v
			|| old->hasSpoiler() != data.is_spoiler();
	}, [&](const MTPDmessageMediaDocument &data) {
		const auto doc = data.vdocument();
		return !old->document() || !doc || doc->type() != mtpc_document
			|| old->document()->id != doc->c_document().vid().v
			|| old->hasSpoiler() != data.is_spoiler();
	}, [&](const MTPDmessageMediaPoll &data) {
		return pollChanged(item, data.vpoll().data());
	}, [&](const MTPDmessageMediaToDo &data) {
		const auto todo = old->todolist();
		const auto &next = data.vtodo().data();
		const auto &tasks = next.vlist().v;
		if (!todo || todo->title != Api::ParseTextWithEntities(session, next.vtitle())
			|| todo->items.size() != size_t(tasks.size())) {
			return true;
		}
		for (auto i = 0; i != tasks.size(); ++i) {
			if (todo->items[i].text != Api::ParseTextWithEntities(
					session, tasks[i].data().vtitle())) {
				return true;
			}
		}
		return false;
	}, [&](const auto &) {
		return old->archiveMedia() || old->poll() || old->todolist();
	});
}

[[nodiscard]] bool contentChanged(
		not_null<HistoryItem*> item,
		const HistoryMessageEdition &edit) {
	const auto page = item->richPage();
	if (page && edit.richPage) {
		const auto full = item->fullRichPage();
		const auto &before = (full && !edit.richPage->part) ? full : page;
		if (!Iv::RichPagesEqual(*before, *edit.richPage)) {
			return true;
		}
		const auto previous = item->Get<HistoryMessageEdited>();
		return edit.richPage->part && edit.editDate > 0
			&& (!previous || edit.editDate > previous->date);
	} else if (page || edit.richPage) {
		return true;
	}
	const auto media = item->media();
	const auto &text = item->originalText();
	const auto changed = (media && text.empty())
		? (media->consumedMessageText() != edit.textWithEntities)
		: (text != edit.textWithEntities);
	return changed || mediaChanged(item, edit.mtpMedia);
}

template<typename DerivedMessage>
std::vector<JelMessageBase> convertToBase(const std::vector<DerivedMessage> &messages) {
	std::vector<JelMessageBase> based;
	based.reserve(messages.size());
	for (const auto &msg : messages) {
		based.push_back(static_cast<JelMessageBase>(msg));
	}
	return based;
}

void map(not_null<HistoryItem*> item, JelMessageBase &message) {
	const ID userId = item->history()->owner().session().userId().bare & PeerId::kChatTypeMask;

	message.userId = userId;
	message.dialogId = getDialogIdFromPeer(item->history()->peer);
	message.groupedId = item->groupId().raw();
	message.peerId = item->history()->peer->id.value & PeerId::kChatTypeMask;
	message.fromId = SerializePeerId(item->from()->id);
	message.topicId = item->history()->isForum() ? item->topicRootId().bare : 0;
	message.messageId = item->id.bare;
	message.date = item->date();
	message.flags = JelMapper::mapItemFlagsToMTPFlags(item);

	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		message.editDate = edited->date;
	} else {
		message.editDate = base::unixtime::now();
	}

	message.views = item->viewsCount();
	message.fwdFlags = 0;
	message.fwdFromId = 0;
	// message.fwdName
	message.fwdDate = 0;
	// message.fwdPostAuthor
	if (const auto msgsigned = item->Get<HistoryMessageSigned>()) {
		message.postAuthor = msgsigned->author.toStdString();
	}
	message.replyFlags = 0;
	message.replyMessageId = 0;
	message.replyPeerId = 0;
	message.replyTopId = 0;
	message.replyForumTopic = false;
	// message.replySerialized
	// message.replyMarkupSerialized
	message.entityCreateDate = base::unixtime::now();

	JelMapper::storeContent(item, message);
}

[[nodiscard]] bool canSaveRevision(not_null<HistoryItem*> item) {
	const auto &settings = JelSettings::getInstance();
	const auto user = item->history()->peer->asUser();
	return settings.saveMessagesHistory()
		&& item->isRegular()
		&& !item->isDeleted()
		&& !item->author()->isSelf()
		&& (!user || !user->isBot() || settings.saveForBots());
}

void saveRevision(not_null<HistoryItem*> item) {
	auto message = EditedMessage();
	map(item, message);
	if (!message.text.empty() || !message.documentSerialized.empty()) {
		JelDatabase::addEditedMessage(message);
	}
}

} // namespace

void saveBeforeEdit(
		not_null<HistoryItem*> item,
		const HistoryMessageEdition &edit) {
	if (canSaveRevision(item) && contentChanged(item, edit)) {
		saveRevision(item);
	}
}

void saveBeforeListChange(not_null<HistoryItem*> item) {
	FiltersController::invalidate(item);
	if (canSaveRevision(item)) {
		saveRevision(item);
	}
}

void saveBeforePollUpdate(not_null<HistoryItem*> item, const MTPDpoll &poll) {
	if (pollChanged(item, poll)) {
		saveBeforeListChange(item);
	}
}

std::vector<JelMessageBase> getEditedMessages(ID userId, ID dialogId, ID msgId, ID minId, ID maxId, int totalLimit) {
	return convertToBase(JelDatabase::getEditedMessages(userId, dialogId, msgId, minId, maxId, totalLimit));
}

bool hasRevisions(not_null<PeerData*> peer, MsgId messageId) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	return JelDatabase::hasRevisions(userId, getDialogIdFromPeer(peer), messageId.bare);
}

bool hasRevisions(not_null<HistoryItem*> item) {
	return hasRevisions(item->history()->peer, item->id);
}

void addDeletedMessage(not_null<HistoryItem*> item) {
	auto message = DeletedMessage();
	map(item, message);

	if (message.text.empty() && message.documentSerialized.empty()) {
		return;
	}

	JelDatabase::addDeletedMessage(message);
}

std::vector<JelMessageBase>
getDeletedMessages(ID userId, ID dialogId, ID topicId, ID minId, ID maxId, int totalLimit, const QString &searchQuery) {
	return convertToBase(
		JelDatabase::getDeletedMessages(userId, dialogId, topicId, minId, maxId, totalLimit, searchQuery.toStdString()));
}

bool hasDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	return JelDatabase::hasDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
}

void removeDeletedMessage(not_null<HistoryItem*> item) {
	const auto peer = item->history()->peer;
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	JelDatabase::removeDeletedMessage(userId, getDialogIdFromPeer(peer), item->id.bare);
}

void clearDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	JelDatabase::clearDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
}

}
