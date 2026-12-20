// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/utils/jel_mapper.h"

#include "apiwrap.h"
#include "api/api_text_entities.h"
#include "data/data_document.h"
#include "data/data_forum_topic.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "iv/iv_rich_page.h"
#include "iv/iv_rich_message_serializer.h"
#include "jel/data/article_archive.h"
#include "jel/data/entities.h"
#include "lang/lang_keys.h"
#include "mtproto/connection_abstract.h"
#include "mtproto/details/mtproto_dump_to_text.h"

#include <cstring>

namespace JelMapper {
namespace {

constexpr auto kArticle = -1;
constexpr auto kAttachment = -2;
constexpr auto kAttachmentWithCaption = -3;

constexpr auto kMessageFlagUnread = 0x00000001;
constexpr auto kMessageFlagOut = 0x00000002;
constexpr auto kMessageFlagForwarded = 0x00000004;
constexpr auto kMessageFlagReply = 0x00000008;
constexpr auto kMessageFlagMention = 0x00000010;
constexpr auto kMessageFlagContentUnread = 0x00000020;
constexpr auto kMessageFlagHasMarkup = 0x00000040;
constexpr auto kMessageFlagHasEntities = 0x00000080;
constexpr auto kMessageFlagHasFromId = 0x00000100;
constexpr auto kMessageFlagHasMedia = 0x00000200;
constexpr auto kMessageFlagHasViews = 0x00000400;
constexpr auto kMessageFlagHasBotId = 0x00000800;
constexpr auto kMessageFlagIsSilent = 0x00001000;
constexpr auto kMessageFlagIsPost = 0x00004000;
constexpr auto kMessageFlagEdited = 0x00008000;
constexpr auto kMessageFlagHasPostAuthor = 0x00010000;
constexpr auto kMessageFlagIsGrouped = 0x00020000;
constexpr auto kMessageFlagFromScheduled = 0x00040000;
constexpr auto kMessageFlagHasReactions = 0x00100000;
constexpr auto kMessageFlagHideEdit = 0x00200000;
constexpr auto kMessageFlagRestricted = 0x00400000;
constexpr auto kMessageFlagHasReplies = 0x00800000;
constexpr auto kMessageFlagIsPinned = 0x01000000;
constexpr auto kMessageFlagHasTTL = 0x02000000;
constexpr auto kMessageFlagNoForwards = 0x04000000;
constexpr auto kMessageFlagInvertMedia = 0x08000000;
constexpr auto kMessageFlagHasSavedPeer = 0x10000000;

template<typename MTPObject>
std::vector<char> serializeObject(const MTPObject &object) {
	mtpBuffer buffer;
	object.write(buffer);

	const auto from = reinterpret_cast<char*>(buffer.data());
	const auto end = from + buffer.size() * sizeof(mtpPrime);

	std::vector<char> entities(from, end);
	return entities;
}

template<typename MTPObject>
std::optional<MTPObject> deserializeObject(const std::vector<char> &bytes) {
	if (bytes.empty() || bytes.size() % sizeof(mtpPrime)) {
		return std::nullopt;
	}
	auto buffer = mtpBuffer(bytes.size() / sizeof(mtpPrime));
	std::memcpy(buffer.data(), bytes.data(), bytes.size());
	auto from = buffer.constData();
	const auto end = from + buffer.size();
	auto data = MTPObject();
	if (!data.read(from, end) || from != end) {
		return std::nullopt;
	}
	return data;
}

[[nodiscard]] TextWithEntities archiveText(
		not_null<HistoryItem*> item,
		JelMessageBase &message) {
	if (const auto page = BestArticle(item->fullRichPage(), item->richPage())) {
		const auto source = ArchiveArticle<MTPRichMessage>(
			*page,
			[&](const Iv::RichPage &page) {
				return Iv::SerializeInputRichMessage(
					&item->history()->session(),
					page,
					Iv::SerializeInputRichMessageMode::FinalSubmit).value;
			},
			[](const MTPDinputRichMessage &data) {
				using Flag = MTPDrichMessage::Flag;
				return MTP_richMessage(
					MTP_flags(data.is_rtl() ? Flag::f_rtl : Flag()),
					data.vblocks(),
					MTP_vector<MTPPhoto>(),
					MTP_vector<MTPDocument>());
			});
		if (source) {
			message.documentType = kArticle;
			message.documentSerialized = serializeObject(*source);
		} else if (!page->part) {
			LOG(("JelArchive: incomplete or unserializable article, saving text only."));
		}
		auto text = Iv::FlattenRichPageToSimpleText(*page);
		if (page->part) {
			text.append(QChar(0x2026));
		}
		return text;
	}
	if (item->isService()) {
		return TextWithEntities::Simple(item->notificationText().text);
	}
	const auto &caption = item->originalText();
	const auto media = item->media();
	if (!media) {
		return caption;
	}
	if (const auto wire = media->archiveMedia()) {
		message.documentType = caption.empty()
			? kAttachment
			: kAttachmentWithCaption;
		message.documentSerialized = serializeObject(*wire);
	}
	if (media->poll() || media->todolist() || media->location()
		|| media->sharedContact()) {
		auto text = media->clipboardText().rich;
		if (!text.empty()) {
			return text;
		}
	}
	if (!caption.empty()) {
		return caption;
	}
	auto text = TextWithEntities::Simple(media->notificationText().text);
	if (const auto consumed = media->consumedMessageText(); !consumed.empty()) {
		text.append(u"\n"_q).append(consumed);
	}
	return text.empty()
		? TextWithEntities::Simple(tr::lng_in_dlg_file(tr::now))
		: text;
}

} // namespace

void storeContent(not_null<HistoryItem*> item, JelMessageBase &message) {
	const auto text = archiveText(item, message);
	message.text = text.text.toStdString();
	if (!text.entities.empty()) {
		message.textEntities = serializeObject(Api::EntitiesToMTP(
			&item->history()->session(),
			text.entities));
	}
}

not_null<HistoryItem*> restoreContent(
		not_null<History*> history,
		HistoryItemCommonFields fields,
		const JelMessageBase &message) {
	if (message.flags & kMessageFlagNoForwards) {
		fields.flags |= MessageFlag::JelNoForwards;
	}
	if (message.flags & kMessageFlagInvertMedia) {
		fields.flags |= MessageFlag::InvertMedia;
	}
	auto text = TextWithEntities::Simple(QString::fromStdString(message.text));
	if (const auto entities = deserializeObject<MTPVector<MTPMessageEntity>>(
			message.textEntities)) {
		text.entities = Api::EntitiesFromMTP(&history->session(), entities->v);
	}
	if (message.documentType == kArticle) {
		if (const auto wire = deserializeObject<MTPRichMessage>(
				message.documentSerialized)) {
			const auto page = Iv::ParseRichPage(&history->session(), *wire);
			if (page && !page->blocks.empty()) {
				const auto item = history->makeMessage(
					std::move(fields),
					page->part ? text : Iv::FlattenRichPageSummary(page),
					MTP_messageMediaEmpty());
				item->setRichPage(page);
				return item;
			}
		}
	} else if (message.documentType == kAttachment
		|| message.documentType == kAttachmentWithCaption) {
		const auto wire = deserializeObject<MTPMessageMedia>(
			message.documentSerialized);
		const auto caption = (message.documentType == kAttachment)
			? TextWithEntities()
			: text;
		auto &owner = history->owner();
		if (wire && wire->type() == mtpc_messageMediaPhoto) {
			const auto &data = wire->c_messageMediaPhoto();
			if (const auto photo = data.vphoto()
				; photo && photo->type() == mtpc_photo && !data.vttl_seconds()) {
				const auto loaded = owner.photo(photo->c_photo().vid().v);
				fields.mediaSpoiler = data.is_spoiler();
				const auto image = loaded->isNull()
					? owner.processPhoto(*photo)
					: loaded;
				if (!image->isNull()) {
					return history->makeMessage(std::move(fields), image, caption);
				}
			}
		} else if (wire && wire->type() == mtpc_messageMediaDocument) {
			const auto &data = wire->c_messageMediaDocument();
			if (const auto doc = data.vdocument()
				; doc && doc->type() == mtpc_document && !data.vttl_seconds()) {
				const auto loaded = owner.document(doc->c_document().vid().v);
				fields.mediaSpoiler = data.is_spoiler();
				const auto file = loaded->isNull()
					? owner.processDocument(*doc)
					: loaded;
				if (!file->isNull()) {
					return history->makeMessage(std::move(fields), file, caption);
				}
			}
		}
	}
	return history->makeMessage(
		std::move(fields),
		text,
		MTP_messageMediaEmpty());
}

int mapItemFlagsToMTPFlags(not_null<HistoryItem*> item) {
	int flags = 0;

	const auto topic = item->topic();
	const auto thread = topic ? static_cast<Data::Thread*>(topic) : item->history();
	if (item->unread(thread)) {
		flags |= kMessageFlagUnread;
	}

	if (item->out()) {
		flags |= kMessageFlagOut;
	}

	if (item->Get<HistoryMessageForwarded>()) {
		flags |= kMessageFlagForwarded;
	}

	if (item->Get<HistoryMessageReply>()) {
		flags |= kMessageFlagReply;
	}

	if (item->mentionsMe()) {
		flags |= kMessageFlagMention;
	}

	if (item->hasUnreadMediaFlag()) {
		flags |= kMessageFlagContentUnread;
	}

	if (item->definesReplyKeyboard()) {
		flags |= kMessageFlagHasMarkup;
	}

	if (!item->originalText().entities.empty()) {
		flags |= kMessageFlagHasEntities;
	}

	if (item->displayFrom()) {
		// todo: maybe wrong
		flags |= kMessageFlagHasFromId;
	}

	if (item->media()) {
		flags |= kMessageFlagHasMedia;
	}

	if (item->hasViews()) {
		flags |= kMessageFlagHasViews;
	}

	if (item->viaBot()) {
		flags |= kMessageFlagHasBotId;
	}

	if (item->isSilent()) {
		flags |= kMessageFlagIsSilent;
	}

	if (item->isPost()) {
		flags |= kMessageFlagIsPost;
	}

	if (item->Get<HistoryMessageEdited>()) {
		flags |= kMessageFlagEdited;
	}

	if (item->Get<HistoryMessageSigned>()) {
		flags |= kMessageFlagHasPostAuthor;
	}

	if (item->groupId()) {
		flags |= kMessageFlagIsGrouped;
	}

	if (item->isScheduled()) {
		flags |= kMessageFlagFromScheduled;
	}

	if (!item->reactions().empty()) {
		flags |= kMessageFlagHasReactions;
	}

	if (item->hideEditedBadge()) {
		flags |= kMessageFlagHideEdit;
	}

	if (item->hasPossibleRestrictions()) {
		flags |= kMessageFlagRestricted;
	}

	if (item->repliesCount() > 0) {
		flags |= kMessageFlagHasReplies;
	}

	if (item->isPinned()) {
		flags |= kMessageFlagIsPinned;
	}

	if (item->ttlDestroyAt() > 0) {
		flags |= kMessageFlagHasTTL;
	}

	if (item->isJelNoForwards()
		|| item->history()->peer->isJelNoForwards()
		|| item->from()->isJelNoForwards()
		|| (item->media() && item->media()->ttlSeconds())) {
		flags |= kMessageFlagNoForwards;
	}

	if (item->invertMedia()) {
		flags |= kMessageFlagInvertMedia;
	}

	if (item->savedFromSender()) {
		// todo: maybe wrong
		flags |= kMessageFlagHasSavedPeer;
	}

	return flags;
}

}
