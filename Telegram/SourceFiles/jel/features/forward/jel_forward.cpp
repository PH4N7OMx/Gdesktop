// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/features/forward/jel_forward.h"

#include "apiwrap.h"
#include "lang_auto.h"
#include "jel/data/article_archive.h"
#include "jel/features/forward/forward_plan.h"
#include "jel/features/forward/jel_forward_rich.h"
#include "history/view/controls/history_view_forward_panel.h"
#include "jel/features/forward/jel_sync.h"
#include "jel/features/forward/message_content.h"
#include "jel/utils/media_details.h"
#include "base/algorithm.h"
#include "crl/crl_async.h"
#include "crl/crl_on_main.h"
#include "data/data_changes.h"
#include "data/data_chat_participant_status.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "history/history_item_helpers.h"
#include "iv/iv_rich_page.h"
#include "storage/localimageloader.h"
#include "storage/storage_account.h"
#include "storage/storage_media_prepare.h"
#include "styles/style_boxes.h"
#include "ui/chat/attach/attach_prepare.h"
#include "window/window_session_controller.h"

#include <QtCore/QFile>
#include <algorithm>
#include <atomic>
#include <vector>

namespace JelForward {
namespace {

struct ForwardItem {
	FullMsgId id;
	MessageGroupId groupId;
	DocumentData *document = nullptr;
	PhotoData *photo = nullptr;
	TextWithTags text;
	std::shared_ptr<const Iv::RichPage> rich;
	QString name;
	qint64 size = 0;
	int64 duration = 0;
	bool sticker = false;
	bool voice = false;
	bool round = false;
	bool video = false;
	bool spoiler = false;
	bool invert = false;
};

struct Chunk {
	MessageIdsList ids;
	std::vector<ForwardItem> copies;
};

struct ForwardState {
	std::atomic<bool> stopped = false;
	std::atomic<bool> downloading = false;
	std::atomic<int> sent = 0;
	std::atomic<int> chunk = 1;
	int total = 0;
	int chunks = 0;
	FnMut<void()> success;
};

using State = std::shared_ptr<ForwardState>;
Jobs<const Main::Session*, PeerId, State> States;

State Current(const Main::Session &session, PeerId id) {
	return States.current(&session, id);
}

void Refresh(const Main::Session &session, PeerId id) {
	session.changes().peerUpdated(
		session.data().peer(id),
		Data::PeerUpdate::Flag::Rights);
}

void Finish(const Main::Session &session, PeerId id, const State &state) {
	if (States.finish(&session, id, state)) {
		Refresh(session, id);
	}
}

bool NeedsCopy(not_null<HistoryItem*> item) {
	return isFullJelForwardNeeded(item) || isJelForwardNeeded(item);
}

std::vector<Chunk> Prepare(
		const Data::ResolvedForwardDraft &draft,
		Data::ForwardOptions options,
		bool repeatRich) {
	auto chunks = std::vector<Chunk>();
	const auto plan = Plan(draft.items, [](const auto &item) {
		return item->groupId();
	}, [&](const auto &item) {
		return repeatRich || NeedsCopy(item);
	});
	for (const auto &range : plan) {
		chunks.emplace_back();
		for (auto i = range.from; i < range.till; ++i) {
			const auto item = draft.items[i];
			if (!range.copy) {
				chunks.back().ids.push_back(item->fullId());
				continue;
			}
			const auto media = mediaDownloadable(item->media())
				? item->media()
				: nullptr;
			const auto document = media ? media->document() : nullptr;
			const auto photo = media ? media->photo() : nullptr;
			const auto skipCaption = options == Data::ForwardOptions::NoNamesAndCaptions;
			chunks.back().copies.push_back({
				.id = item->fullId(),
				.groupId = item->groupId(),
				.document = document,
				.photo = photo,
				.text = CaptionForCopy(extractText(item), document || photo, skipCaption),
				.rich = JelMapper::BestArticle(item->fullRichPage(), item->richPage()),
				.name = document ? JelSync::documentFileName(document) : QString(),
				.size = document ? document->size : 0,
				.duration = document && (document->isVoiceMessage() || document->isVideoMessage())
					? document->duration() : 0,
				.sticker = document && document->sticker(),
				.voice = document && document->isVoiceMessage(),
				.round = document && document->isVideoMessage(),
				.video = document && (document->isVideoFile() || document->isGifv()),
				.spoiler = media && media->hasSpoiler(),
				.invert = item->invertMedia(),
			});
		}
	}
	return chunks;
}

int SendMedia(
		not_null<Main::Session*> session,
		Ui::PreparedList &&list,
		const ForwardItem &primary,
		bool photos,
		bool slowmode,
		Api::MessageToSend &&message,
		const Fn<bool()> &cancelled) {
	if (primary.voice || primary.round) {
		auto file = QFile(list.files.front().path);
		if (file.open(QIODevice::ReadOnly)) {
			const auto data = file.readAll();
			if (!data.isEmpty() && data.size() == primary.size) {
				return JelSync::sendVoiceSync(
					session,
					data,
					primary.duration,
					primary.round,
					std::move(message),
					cancelled);
			}
		}
		if (cancelled()) {
			return 0;
		}
	}
	auto way = Ui::SendFilesWay();
	way.setGroupFiles(true);
	way.setSendImagesAsPhotos(photos);
	auto groups = Ui::DivideByGroups(
		std::move(list),
		way,
		slowmode);
	const auto type = (photos || primary.video)
		? SendMediaType::Photo
		: SendMediaType::File;
	auto sent = 0;
	for (auto &group : groups) {
		if (cancelled()) {
			break;
		}
		const auto expected = int(group.list.files.size());
		const auto confirmed = JelSync::sendDocumentSync(
			session,
			group,
			type,
			message.action,
			cancelled);
		sent += confirmed;
		if (confirmed != expected) {
			break;
		}
	}
	return sent;
}

int SendCopy(
		not_null<Main::Session*> session,
		const Api::SendAction &action,
		const std::vector<ForwardItem> &items,
		int &index,
		bool slowmode,
		int sideLimit,
		int previewWidth,
		const Fn<bool()> &cancelled,
		const Fn<void(bool)> &progress) {
	const auto &item = items[index];
	if (item.rich) {
		progress(true);
		const auto sent = forwardRichMessage(session, item.id, action, cancelled, item.rich);
		progress(false);
		if (sent) {
			return 1;
		} else if (cancelled() || !item.rich->part) {
			return 0;
		}
	}
	auto message = Api::MessageToSend(action);
	message.action.options.invertCaption = item.invert;
	message.action.options.suggest = {};
	message.action.options.effectId = 0;
	message.action.replaceMediaOf = 0;
	message.textWithTags = item.text;
	if (item.sticker) {
		return JelSync::sendStickerSync(session, std::move(message), item.document, cancelled);
	}
	if (!item.document && !item.photo) {
		return item.text.empty()
			? 1
			: JelSync::sendMessageSync(session, std::move(message), cancelled);
	}
	progress(true);
	auto list = Ui::PreparedList();
	auto photos = false;
	const auto first = index;
	const auto album = item.groupId.value != 0;
	const ForwardItem *primary = &item;
	for (auto i = first; i < int(items.size()); ++i) {
		const auto &part = items[i];
		if (i > first && (!album || part.groupId != item.groupId)) {
			break;
		}
		index = i;
		if (cancelled()) {
			return 0;
		}
		const auto path = part.document
			? JelSync::loadDocumentSync(session, part.document, part.id, cancelled)
			: QString();
		auto file = Ui::PreparedFile(path);
		if (part.photo) {
			file.content = JelSync::loadPhotoSync(session, part.photo, part.id, cancelled);
		}
		if (cancelled()) {
			return 0;
		}
		if (file.content.isEmpty() && path.isEmpty()) {
			continue;
		}
		if (list.files.empty()) {
			primary = &part;
		}
		file.displayName = part.name;
		file.caption = part.text;
		file.spoiler = part.spoiler;
		Storage::PrepareDetails(file, previewWidth, sideLimit);
		photos = photos || part.photo;
		list.files.emplace_back(std::move(file));
	}
	progress(false);
	if (cancelled()) {
		return 0;
	}
	if (list.files.empty()) {
		return item.text.empty()
			? 1
			: JelSync::sendMessageSync(session, std::move(message), cancelled);
	}
	if (primary != &item) {
		message.textWithTags = primary->text;
		message.action.options.invertCaption = primary->invert;
	}
	return SendMedia(session, std::move(list), *primary, photos, slowmode, std::move(message), cancelled);
}

} // namespace

bool isForwarding(const Main::Session &session, PeerId id) {
	return Current(session, id) != nullptr;
}

void cancelForward(const PeerId &id, const Main::Session &session) {
	if (const auto state = Current(session, id)) {
		state->stopped = true;
		state->success = nullptr;
		Finish(session, id, state);
	}
}

std::pair<QString, QString> stateName(const Main::Session &session, PeerId id) {
	const auto state = Current(session, id);
	if (!state) {
		return {};
	}
	if (state->downloading) {
		return { tr::jel_JelForwardStatusLoadingMedia(tr::now), QString() };
	}
	auto text = tr::jel_JelForwardStatusSentCount(
		tr::now,
		lt_count1,
		QString::number(state->sent.load()),
		lt_count2,
		QString::number(state->total));
	if (state->chunks > 1) {
		text += u" \u2022 "_q + tr::jel_JelForwardStatusChunkCount(
			tr::now,
			lt_count1,
			QString::number(state->chunk.load()),
			lt_count2,
			QString::number(state->chunks));
	}
	return { tr::jel_JelForwardStatusForwarding(tr::now), text };
}

bool isJelForwardNeeded(const HistoryItemsList &items) {
	return std::ranges::any_of(items, NeedsCopy);
}

bool isJelForwardNeeded(not_null<HistoryItem*> item) {
	return item->isDeleted()
		|| (item->isAdminLogEntry() && item->richPage())
		|| item->isJelNoForwards()
		|| (item->media() && item->media()->ttlSeconds());
}

bool isFullJelForwardNeeded(not_null<HistoryItem*> item) {
	return item->from()->isJelNoForwards() || item->history()->peer->isJelNoForwards();
}

void forwardMessages(
		not_null<Main::Session*> session,
		const Api::SendAction &action,
		const Data::ResolvedForwardDraft &draft,
		TextWithTags comment,
		FnMut<void()> success) {
	if (draft.items.empty() || &action.history->session() != session.get()) {
		return;
	}
	for (const auto &item : draft.items) {
		if (&item->history()->session() != session.get()) {
			if (const auto window = session->tryResolveWindow()) {
				window->showToast(tr::lng_forward_cant(tr::now));
			}
			return;
		}
	}
	if (const auto error = GetErrorForSending(action.history->peer, {
			.topicRootId = action.replyTo.topicRootId,
			.forward = &draft.items,
			.text = &comment,
		})) {
		if (const auto window = session->tryResolveWindow()) {
			Data::ShowSendErrorToast(window, action.history->peer, error);
		}
		return;
	}
	const auto options = HistoryView::Controls::NormalizeForwardOptions(
		session, draft.items, draft.options);
	const auto repeatRich = action.replyTo.messageId
		&& draft.items.size() == 1 && draft.items.front()->richPage();
	auto chunks = Prepare(draft, options, repeatRich);
	if (chunks.empty()) {
		return;
	}
	const auto slowmode = action.history->peer->slowmodeApplied();
	const auto sideLimit = PhotoSideLimit();
	const auto previewWidth = int(st::sendMediaPreviewSize);
	const auto id = action.history->peer->id;
	const auto state = std::make_shared<ForwardState>();
	state->success = std::move(success);
	state->total = int(draft.items.size());
	state->chunks = int(chunks.size());
	if (States.add(session.get(), id, state)) {
		session->lifetime().add([key = session.get()] {
			States.stop(key, [](const State &job) {
				job->stopped = true;
				job->success = nullptr;
			});
		});
	}
	Refresh(*session, id);
	const auto cancelled = [=] { return state->stopped.load(); };
	const auto progress = [=](bool downloading) {
		state->downloading = downloading;
		crl::on_main([=] {
			if (!cancelled()) {
				Refresh(*session, id);
			}
		});
	};
	crl::async([=, chunks = std::move(chunks)] {
		const auto finish = gsl::finally([&] {
			crl::on_main([=] {
				if (state->stopped.exchange(true)) {
					return;
				}
				Finish(*session, id, state);
				if (state->sent == state->total) {
					if (state->success) {
						state->success();
					}
				} else if (const auto window = session->tryResolveWindow()) {
					window->showToast(tr::jel_JelForwardIncomplete(
						tr::now,
						lt_count1,
						QString::number(state->sent.load()),
						lt_count2,
						QString::number(state->total)));
				}
			});
		});
		if (!comment.text.isEmpty()) {
			auto message = Api::MessageToSend(action);
			message.textWithTags = comment;
			message.action.clearDraft = false;
			if (!JelSync::sendMessageSync(session, std::move(message), cancelled)) {
				return;
			}
		}
		for (auto i = 0; i < int(chunks.size()) && !cancelled(); ++i) {
			state->chunk = i + 1;
			const auto &chunk = chunks[i];
			progress(false);
			if (!chunk.ids.empty()) {
				const auto confirmed = JelSync::forwardMessagesSync(
					session,
					chunk.ids,
					action,
					options,
					cancelled);
				state->sent += confirmed;
				if (confirmed != int(chunk.ids.size())) {
					return;
				}
			}
			for (auto j = 0; j < int(chunk.copies.size()) && !cancelled(); ++j) {
				const auto confirmed = SendCopy(
					session, action, chunk.copies, j, slowmode,
					sideLimit, previewWidth, cancelled, progress);
				state->sent += confirmed;
				progress(false);
			}
		}
	});
}

} // namespace JelForward
