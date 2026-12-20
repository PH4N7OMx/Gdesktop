// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/features/forward/jel_sync.h"

#include "api/api_common.h"
#include "api/api_sending.h"
#include "apiwrap.h"
#include "jel/features/forward/jel_forward.h"
#include "jel/features/forward/forward_plan.h"
#include "jel/core/timed_count_down_latch.h"
#include "jel/features/ghost/ghost_actions.h"
#include "base/algorithm.h"
#include "base/base_file_utilities.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "crl/crl_on_main.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_helpers.h"
#include "iv/iv_rich_page.h"
#include "main/main_session.h"
#include "storage/localimageloader.h"
#include "ui/image/image.h"

#include <QtCore/QBuffer>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <set>
#include <utility>

namespace JelSync {
namespace {

constexpr auto kDocumentDownloadTimeout = std::chrono::minutes(15);
constexpr auto kDownloadWaitStep = std::chrono::milliseconds(100);

enum class DownloadWaitResult {
	Completed,
	Cancelled,
	TimedOut,
};

struct ActiveDocumentDownload {
	QString path;
	QString readyPath;
	TimedCountDownLatch done{ 1 };
	rpl::lifetime lifetime;
	int consumers = 1;
	bool allowSizeFallback = false;
};

struct DocumentDownloadRegistration {
	std::shared_ptr<ActiveDocumentDownload> state;
	bool owner = false;
};

using ActiveDocumentDownloads = base::flat_map<
	DocumentData*,
	std::shared_ptr<ActiveDocumentDownload>>;

[[nodiscard]] std::mutex &DocumentDownloadsMutex() {
	static auto result = std::mutex();
	return result;
}

[[nodiscard]] ActiveDocumentDownloads &DocumentDownloads() {
	static auto result = ActiveDocumentDownloads();
	return result;
}

[[nodiscard]] DocumentDownloadRegistration RegisterDocumentDownload(
		not_null<DocumentData*> document) {
	const auto lock = std::lock_guard(DocumentDownloadsMutex());
	auto &active = DocumentDownloads();
	const auto i = active.find(document);
	if (i != active.end()) {
		++i->second->consumers;
		return { i->second, false };
	}
	auto state = std::make_shared<ActiveDocumentDownload>();
	active.emplace(document, state);
	return { std::move(state), true };
}

void FinishDocumentDownload(
		DocumentData *document,
		const std::shared_ptr<ActiveDocumentDownload> &state) {
	{
		const auto lock = std::lock_guard(DocumentDownloadsMutex());
		auto &active = DocumentDownloads();
		const auto i = active.find(document);
		if (i != active.end() && i->second == state) {
			active.erase(i);
		}
	}
	state->done.countDown();
}

void ReleaseDocumentDownloadConsumer(
		DocumentData *document,
		const std::shared_ptr<ActiveDocumentDownload> &state) {
	auto released = false;
	{
		const auto lock = std::lock_guard(DocumentDownloadsMutex());
		Expects(state->consumers > 0);
		--state->consumers;
		if (state->consumers == 0) {
			auto &active = DocumentDownloads();
			const auto i = active.find(document);
			if (i != active.end() && i->second == state) {
				active.erase(i);
				released = true;
			}
		}
	}
	if (released) {
		crl::on_main([=] { state->lifetime.destroy(); });
		state->done.countDown();
	}
}

[[nodiscard]] DownloadWaitResult WaitForDownload(
		TimedCountDownLatch &done,
		std::chrono::milliseconds timeout,
		const Fn<bool()> &cancelled) {
	const auto deadline = std::chrono::steady_clock::now() + timeout;
	while (true) {
		if (done.await(std::chrono::milliseconds(0))) {
			return DownloadWaitResult::Completed;
		}
		if (cancelled && cancelled()) {
			return DownloadWaitResult::Cancelled;
		}
		const auto remaining = std::chrono::duration_cast<
			std::chrono::milliseconds>(
			deadline - std::chrono::steady_clock::now());
		if (remaining <= std::chrono::milliseconds(0)) {
			return DownloadWaitResult::TimedOut;
		}
		if (done.await(std::min(
				remaining,
				kDownloadWaitStep))) {
			return DownloadWaitResult::Completed;
		}
	}
}

[[nodiscard]] bool SameFilePath(const QString &left, const QString &right) {
	const auto leftInfo = QFileInfo(left);
	const auto rightInfo = QFileInfo(right);
	const auto leftCanonical = leftInfo.canonicalFilePath();
	const auto rightCanonical = rightInfo.canonicalFilePath();
	if (!leftCanonical.isEmpty() && !rightCanonical.isEmpty()) {
		return leftCanonical == rightCanonical;
	}
#ifdef Q_OS_WIN
	return leftInfo.absoluteFilePath().compare(
		rightInfo.absoluteFilePath(),
		Qt::CaseInsensitive) == 0;
#else // Q_OS_WIN
	return leftInfo.absoluteFilePath() == rightInfo.absoluteFilePath();
#endif // !Q_OS_WIN
}

[[nodiscard]] bool FileHasExactSize(const QString &path, int64 expectedSize) {
	const auto info = QFileInfo(path);
	return !path.isEmpty()
		&& info.isFile()
		&& info.size() == expectedSize;
}

[[nodiscard]] bool DocumentReady(
		not_null<DocumentData*> document,
		const QString &path) {
	const auto loaded = document->filepath(true);
	return !path.isEmpty()
		&& !loaded.isEmpty()
		&& SameFilePath(path, loaded)
		&& FileHasExactSize(path, document->size);
}

void CompleteDocumentDownload(
		not_null<DocumentData*> document,
		const std::shared_ptr<ActiveDocumentDownload> &state) {
	if (document->loading()) {
		return;
	}
	const auto released = state->done.await(std::chrono::milliseconds(0));
	const auto ready = state->allowSizeFallback
		? FileHasExactSize(state->path, document->size)
		: (document->status != FileDownloadFailed
			&& !document->cancelled()
			&& DocumentReady(document, state->path));
	if (!ready) {
		QFile::remove(state->path);
		state->path.clear();
	} else if (!released) {
		state->readyPath = state->path;
	}
	state->lifetime.destroy();
	if (!released) {
		FinishDocumentDownload(document, state);
	}
}

[[nodiscard]] QString GeneratedDocumentName(
		not_null<DocumentData*> document,
		const QString &prefix,
		const QString &extension) {
	return prefix
		+ QString::number(document->getDC())
		+ u"_"_q
		+ QString::number(document->id)
		+ extension;
}

[[nodiscard]] QString DocumentFileName(not_null<DocumentData*> document) {
	if (!document->filename().isEmpty()) {
		return base::FileNameFromUserString(document->filename());
	}
	if (document->isVoiceMessage()) {
		return GeneratedDocumentName(document, u"audio_"_q, u".ogg"_q);
	}
	if (document->isVideoMessage()) {
		return GeneratedDocumentName(document, u"round_"_q, u".mp4"_q);
	}
	if (document->isGifv()) {
		return GeneratedDocumentName(document, u"gif_"_q, u".gif"_q);
	}
	if (document->isVideoFile()) {
		return GeneratedDocumentName(document, u"video_"_q, u".mp4"_q);
	}
	return {};
}

QString pathForSave(not_null<Main::Session*> session) {
	auto path = Core::App().settings().downloadPath();
	if (path.isEmpty()) {
		return File::DefaultDownloadPath(session);
	}
	if (path == FileDialog::Tmp()) {
		return session->local().tempDirectory();
	}
	return path;
}

} // namespace

bool onMain(const Fn<bool()> &cancelled, Fn<void()> callback) {
	const auto latch = std::make_shared<TimedCountDownLatch>(1);
	crl::on_main([=, callback = std::move(callback)] {
		if (!cancelled()) {
			callback();
		}
		latch->countDown();
	});
	return WaitForDownload(*latch, std::chrono::minutes(1), cancelled)
		== DownloadWaitResult::Completed && !cancelled();
}

QString documentFileName(not_null<DocumentData*> document) {
	return DocumentFileName(document);
}

QString loadDocumentSync(
		not_null<Main::Session*> session,
		not_null<DocumentData*> data,
		Data::FileOrigin origin,
		const Fn<bool()> &cancelled) {
	if (cancelled && cancelled()) {
		return {};
	}
	struct DocumentSource {
		QString loaded;
		QString directory;
		QString filename;
		int64 size = 0;
	};
	const auto source = std::make_shared<DocumentSource>();
	if (!onMain(cancelled, [=] {
		source->loaded = data->filepath(true);
		source->directory = pathForSave(session);
		source->filename = DocumentFileName(data);
		source->size = data->size;
	})) {
		return {};
	}
	const auto expectedSize = source->size;
	const auto registration = RegisterDocumentDownload(data);
	const auto releaseConsumer = gsl::finally([&] {
		ReleaseDocumentDownloadConsumer(data, registration.state);
	});
	if (!registration.owner) {
		const auto waitResult = WaitForDownload(
				registration.state->done,
				kDocumentDownloadTimeout,
				cancelled);
		if (waitResult != DownloadWaitResult::Completed) {
			return {};
		}
		const auto path = registration.state->readyPath;
		return FileHasExactSize(path, expectedSize) ? path : QString();
	}
	auto registrationActive = true;
	auto reserved = false;
	const auto cleanup = gsl::finally([&] {
		if (!registrationActive) {
			return;
		}
		if (reserved) {
			QFile::remove(registration.state->path);
		}
		registration.state->path.clear();
		FinishDocumentDownload(data, registration.state);
	});
	auto path = source->loaded;
	if (FileHasExactSize(path, expectedSize)) {
		registration.state->path = path;
		registration.state->readyPath = path;
		registrationActive = false;
		FinishDocumentDownload(data, registration.state);
		return path;
	}
	if (source->directory.isEmpty() || source->filename.isEmpty()) {
		return {};
	}
	while (!cancelled()) {
		path = filedialogNextFilename(source->filename, QString(), source->directory);
		if (path.isEmpty()) {
			return {};
		}
		if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
			return {};
		}
		auto reservation = QFile(path);
		if (reservation.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
			reservation.close();
			reserved = true;
			break;
		}
		if (!QFile::exists(path)) {
			return {};
		}
	}
	registration.state->path = path;
	if (cancelled && cancelled()) {
		return {};
	}

	const auto state = registration.state;
	registrationActive = false;
	crl::on_main([=] {
		if (cancelled() || state->done.await(std::chrono::milliseconds(0))) {
			QFile::remove(path);
			FinishDocumentDownload(data, state);
			return;
		}
		const auto documentId = data->id;
		data->save(origin, path);
		state->allowSizeFallback = !data->loading();
		if (!data->loading()) {
			CompleteDocumentDownload(data, state);
			return;
		}

		session->data().documentLoadProgress(
		) | rpl::filter([=](not_null<DocumentData*> changed) {
			return changed->id == documentId
				&& !changed->loading();
		}) | rpl::on_next([=](not_null<DocumentData*> changed) {
			CompleteDocumentDownload(changed, state);
		}, state->lifetime);
	});
	const auto waitResult = WaitForDownload(
			registration.state->done,
			kDocumentDownloadTimeout,
			cancelled);
	if (waitResult != DownloadWaitResult::Completed) {
		return {};
	}
	path = registration.state->readyPath;
	return FileHasExactSize(path, expectedSize) ? path : QString();
}

namespace {

struct SendResult {
	explicit SendResult(int count = 1) : done(count) {
	}

	TimedCountDownLatch done;
	std::atomic<int> sent = 0;
};

int WaitForSend(
		const std::shared_ptr<SendResult> &result,
		const Fn<bool()> &cancelled) {
	const auto status = WaitForDownload(
		result->done,
		std::chrono::minutes(5),
		cancelled);
	if (status == DownloadWaitResult::TimedOut) {
		LOG(("JelForward: send confirmation timed out."));
	}
	return result->sent.load();
}

} // namespace

int forwardMessagesSync(
		not_null<Main::Session*> session,
		const MessageIdsList &ids,
		const Api::SendAction &action,
		Data::ForwardOptions options,
		const Fn<bool()> &cancelled) {
	const auto result = std::make_shared<SendResult>();
	crl::on_main([=] {
		if (cancelled()) {
			return;
		}
		auto items = session->data().idsToItems(ids);
		if (items.size() != ids.size() || JelForward::isJelForwardNeeded(items)) {
			result->done.countDown();
			return;
		}
		session->api().forwardMessages(
			Data::ResolvedForwardDraft(std::move(items), options),
			action,
			[=] { result->done.countDown(); },
			[=](const MessageIdsList &sent) {
				if (sent.empty()) {
					result->done.countDown();
				} else {
					result->sent += int(sent.size());
				}
			});
	});
	return WaitForSend(result, cancelled);
}

QByteArray loadPhotoSync(
		not_null<Main::Session*> session,
		not_null<PhotoData*> photo,
		Data::FileOrigin origin,
		const Fn<bool()> &cancelled) {
	if (cancelled()) {
		return {};
	}
	struct PhotoResult {
		QByteArray bytes;
		QImage image;
		TimedCountDownLatch done{ 1 };
		rpl::lifetime lifetime;
	};
	const auto result = std::make_shared<PhotoResult>();
	crl::on_main([=] {
		if (cancelled()) {
			return;
		}
		const auto view = photo->createMediaView();
		if (!view) {
			result->done.countDown();
			return;
		}
		view->wanted(Data::PhotoSize::Large, origin);
		const auto ready = [=] {
			if (!cancelled()) {
				result->bytes = view->imageBytes(Data::PhotoSize::Large);
				if (result->bytes.isEmpty()) {
					if (const auto image = view->image(Data::PhotoSize::Large)) {
						result->image = image->original();
					}
				}
			}
			result->done.countDown();
		};
		if (view->loaded()) {
			ready();
			return;
		}
		session->downloaderTaskFinished() | rpl::filter([=] {
			return !cancelled() && view->loaded();
		}) | rpl::take(1) | rpl::on_next(ready, result->lifetime);
	});
	const auto status = WaitForDownload(result->done, std::chrono::minutes(5), cancelled);
	crl::on_main([=] { result->lifetime.destroy(); });
	if (status != DownloadWaitResult::Completed || cancelled()) {
		return {};
	}
	if (!result->bytes.isEmpty()) {
		return result->bytes;
	}
	auto buffer = QBuffer();
	return !result->image.isNull()
			&& buffer.open(QIODevice::WriteOnly)
			&& result->image.save(&buffer, "JPG")
		? buffer.data()
		: QByteArray();
}

int sendMessageSync(
		not_null<Main::Session*> session,
		Api::MessageToSend &&message,
		const Fn<bool()> &cancelled) {
	const auto result = std::make_shared<SendResult>();
	crl::on_main([=, message = std::move(message)]() mutable {
		if (!cancelled()) {
			session->api().sendMessage(
				std::move(message),
				std::nullopt,
				[=](bool sent) {
					result->sent = sent ? 1 : 0;
					result->done.countDown();
				});
		}
	});
	return WaitForSend(result, cancelled);
}

namespace {

template <typename Start>
int SendMediaAndWait(
		not_null<Main::Session*> session,
		int count,
		const Fn<bool()> &cancelled,
		Start start) {
	const auto result = std::make_shared<SendResult>(count);
	const auto lifetime = std::make_shared<rpl::lifetime>();
	crl::on_main([=, start = std::move(start)]() mutable {
		if (cancelled()) {
			return;
		}
		const auto pending = std::make_shared<JelForward::PendingMedia<FullMsgId>>(count);
		const auto finish = [=](FullMsgId id, bool sent) {
			if (pending->finish(id)) {
				if (sent) {
					++result->sent;
				}
				result->done.countDown();
			}
		};
		auto &data = session->data();
		data.itemIdChanged() | rpl::on_next([=](const Data::Session::IdChange &change) {
			finish(FullMsgId(change.newId.peer, change.oldId), true);
		}, *lifetime);
		data.itemDataChanges() | rpl::on_next([=](not_null<HistoryItem*> item) {
			if (item->hasFailed()) {
				finish(item->fullId(), false);
			}
		}, *lifetime);
		const auto failed = [=](FullMsgId id) { finish(id, false); };
		session->uploader().photoFailed() | rpl::on_next(failed, *lifetime);
		session->uploader().documentFailed() | rpl::on_next(failed, *lifetime);
		data.itemRemoved() | rpl::on_next([=](not_null<const HistoryItem*> item) {
			finish(item->fullId(), false);
		}, *lifetime);
		start([=](FullMsgId id) {
			if (!pending->registerId(id)) {
				result->done.countDown();
			}
		});
	});
	const auto sent = WaitForSend(result, cancelled);
	crl::on_main([=] { lifetime->destroy(); });
	return sent;
}

} // namespace

int sendDocumentSync(
		not_null<Main::Session*> session,
		Ui::PreparedGroup &group,
		SendMediaType type,
		const Api::SendAction &action,
		const Fn<bool()> &cancelled) {
	const auto count = int(group.list.files.size());
	if (!count) {
		return 0;
	}
	return SendMediaAndWait(session, count, cancelled, [=, list = std::move(group.list)](
			Fn<void(FullMsgId)> ready) mutable {
		auto album = std::shared_ptr<SendingAlbum>();
		if (count > 1) {
			album = std::make_shared<SendingAlbum>();
		}
		session->api().sendFiles(
			std::move(list),
			type,
			album,
			action,
			std::move(ready),
			cancelled);
	});
}

int sendStickerSync(
		not_null<Main::Session*> session,
		Api::MessageToSend &&message,
		not_null<DocumentData*> document,
		const Fn<bool()> &cancelled) {
	return SendMediaAndWait(session, 1, cancelled, [=, message = std::move(message)](
			Fn<void(FullMsgId)> ready) mutable {
		const auto id = session->data().nextLocalMessageId();
		ready(FullMsgId(message.action.history->peer->id, id));
		Api::SendExistingDocument(std::move(message), document, id);
	});
}

int sendVoiceSync(
		not_null<Main::Session*> session,
		const QByteArray &data,
		int64_t duration,
		bool video,
		Api::MessageToSend &&message,
		const Fn<bool()> &cancelled) {
	return SendMediaAndWait(session, 1, cancelled, [=](Fn<void(FullMsgId)> ready) {
		const auto &action = message.action;
		auto to = FileLoadTo(
			action.history->peer->id,
			action.options,
			action.replyTo,
			action.replaceMediaOf);
		to.localReady = std::move(ready);
		to.cancelled = cancelled;
		session->api().fileLoader()->addTask(std::make_unique<FileLoadTask>(FileLoadTask::VoiceArgs{
			.session = session,
			.voice = data,
			.duration = duration,
			.waveform = QVector<signed char>(),
			.video = video,
			.to = to,
			.caption = message.textWithTags
		}));
	});
}

namespace {

[[nodiscard]] MTPInputMedia UploadedInputMedia(
	const std::shared_ptr<FilePrepareResult> &prepared,
	const Api::RemoteFileInfo &info) {
	if (prepared->type == SendMediaType::Photo) {
		return MTP_inputMediaUploadedPhoto(
			MTP_flags(0),
			info.file,
			MTP_vector<MTPInputDocument>(),
			MTP_int(0),
			MTPInputDocument());
	}

	auto attributes = QVector<MTPDocumentAttribute>();
	prepared->document.match([&](const MTPDdocument &data)
							 {
								 attributes = data.vattributes().v;
							 },
							 [](const auto &)
							 {
							 });
	if (attributes.isEmpty()) {
		attributes.push_back(MTP_documentAttributeFilename(MTP_string(prepared->filename)));
	}

	using Flag = MTPDinputMediaUploadedDocument::Flag;
	auto flags = MTPDinputMediaUploadedDocument::Flags();
	if (prepared->forceFile) {
		flags |= Flag::f_force_file;
	}
	if (info.thumb) {
		flags |= Flag::f_thumb;
	}
	return MTP_inputMediaUploadedDocument(
		MTP_flags(flags),
		info.file,
		info.thumb.value_or(MTPInputFile()),
		MTP_string(prepared->filemime),
		MTP_vector<MTPDocumentAttribute>(std::move(attributes)),
		MTP_vector<MTPInputDocument>(),
		MTPInputPhoto(),
		MTP_int(0),
		MTP_int(0));
}

} // namespace

UploadedFile uploadFileSync(not_null<Main::Session*> session,
							not_null<PeerData*> peer,
							const QString &path,
							SendMediaType type,
							bool forceFile,
							const Fn<bool()> &cancelled,
							const QString &displayName,
							const QByteArray &content) {
	if (cancelled() || (content.isEmpty() && !QFile::exists(path))) {
		return {};
	}

	const auto task = std::make_shared<std::unique_ptr<FileLoadTask>>();
	if (!onMain(cancelled, [=] {
		*task = std::make_unique<FileLoadTask>(FileLoadTask::Args{
			.session = session,
			.filepath = path,
			.content = content,
			.type = type,
			.to = FileLoadTo(peer->id, Api::SendOptions(), FullReplyTo(), MsgId()),
			.forceFile = forceFile,
			.sendLargePhotos = (type == SendMediaType::Photo),
			.displayName = displayName,
		});
	})) {
		return {};
	}
	(*task)->process({ .generateGoodThumbnail = false });
	const auto prepared = (*task)->peekResult();
	if (!prepared || prepared->filesize <= 0) {
		return {};
	}

	const auto info = std::make_shared<std::optional<Api::RemoteFileInfo>>();
	auto uploadLatch = std::make_shared<TimedCountDownLatch>(1);
	auto lifetime = std::make_shared<rpl::lifetime>();
	const auto activeUpload = std::make_shared<FullMsgId>();

	crl::on_main([=]
	{
		if (cancelled && cancelled()) {
			return;
		}
		const auto uploadId = FullMsgId(peer->id, session->data().nextLocalMessageId());
		*activeUpload = uploadId;
		const auto weak = base::make_weak(session);
		lifetime->add([=] {
			if (weak && *activeUpload) {
				weak->uploader().cancel(*activeUpload);
			}
		});
		const auto ready = [=](const Storage::UploadedMedia &data)
		{
			if (data.fullId != uploadId) {
				return;
			}
			*activeUpload = {};
			*info = data.info;
			uploadLatch->countDown();
		};
		const auto failed = [=](const FullMsgId &id)
		{
			if (id == uploadId) {
				*activeUpload = {};
				uploadLatch->countDown();
			}
		};

		session->uploader().photoReady() | rpl::on_next(ready, *lifetime);
		session->uploader().documentReady() | rpl::on_next(ready, *lifetime);
		session->uploader().photoFailed() | rpl::on_next(failed, *lifetime);
		session->uploader().documentFailed() | rpl::on_next(failed, *lifetime);

		session->uploader().upload(uploadId, prepared);
	});

	const auto uploadFinished = WaitForDownload(*uploadLatch, std::chrono::minutes(30), cancelled)
		== DownloadWaitResult::Completed;
	crl::on_main([lifetime = base::take(lifetime)]
	{
		lifetime->destroy();
	});

	if (!uploadFinished || !info->has_value()) {
		return {};
	}

	const auto result = std::make_shared<UploadedFile>();
	auto mediaLatch = std::make_shared<TimedCountDownLatch>(1);

	crl::on_main([=]
	{
		if (cancelled && cancelled()) {
			return;
		}
		session->api().request(MTPmessages_UploadMedia(
			MTP_flags(0),
			MTPstring(),
			peer->input(),
			UploadedInputMedia(prepared, **info)
		)).done([=](const MTPMessageMedia &media)
		{
			media.match([&](const MTPDmessageMediaPhoto &data)
						{
							const auto photo = data.vphoto();
							if (photo && photo->type() == mtpc_photo) {
								result->photo = session->data().processPhoto(*photo);
							}
						},
						[&](const MTPDmessageMediaDocument &data)
						{
							const auto document = data.vdocument();
							if (document && document->type() == mtpc_document) {
								result->document = session->data().processDocument(*document);
							}
						},
						[](const auto &)
						{
						});
			mediaLatch->countDown();
		}).fail([=](const MTP::Error &)
		{
			mediaLatch->countDown();
		}).send();
	});

	const auto mediaFinished = WaitForDownload(*mediaLatch, std::chrono::minutes(5), cancelled)
		== DownloadWaitResult::Completed;

	return mediaFinished ? *result : UploadedFile();
}

std::shared_ptr<const Iv::RichPage> loadFullRichPageSync(
	not_null<Main::Session*> session,
	FullMsgId itemId,
		const Fn<bool()> &cancelled) {
	const auto resolved = std::make_shared<std::shared_ptr<const Iv::RichPage>>();
	auto latch = std::make_shared<TimedCountDownLatch>(1);

	crl::on_main([=]
	{
		if (cancelled()) {
			return;
		}
		const auto item = session->data().message(itemId);
		if (!item) {
			latch->countDown();
			return;
		}
		if (const auto full = item->fullRichPage()) {
			*resolved = full;
			latch->countDown();
			return;
		}

		const auto page = item->richPage();
		if (!page) {
			latch->countDown();
			return;
		}
		if (!page->part || item->isLocal() || item->isDeleted()) {
			*resolved = page->part ? nullptr : page;
			latch->countDown();
			return;
		}

		const auto peer = item->history()->peer;

		session->api().request(MTPmessages_GetRichMessage(
			peer->input(),
			MTP_int(itemId.msg)
		)).done([=](const MTPmessages_Messages &result)
		{
			auto full = std::shared_ptr<const Iv::RichPage>();
			const auto process = [&](const auto &data)
			{
				session->data().processUsers(data.vusers());
				session->data().processChats(data.vchats());
				peer->processTopics(data.vtopics());
				for (const auto &message : data.vmessages().v) {
					if (message.type() != mtpc_message) {
						continue;
					}
					const auto &fields = message.c_message();
					if (MsgId(fields.vid().v) != itemId.msg) {
						continue;
					}
					if (const auto richMessage = fields.vrich_message()) {
						full = Iv::ParseRichPage(session, *richMessage);
					}
					break;
				}
			};
			result.match([](const MTPDmessages_messagesNotModified &)
						 {
						 },
						 [&](const MTPDmessages_channelMessages &data)
						 {
							 process(data);
							 if (const auto channel = peer->asChannel()) {
								 channel->ptsReceived(data.vpts().v);
							 }
						 },
						 [&](const auto &data)
						 {
							 process(data);
						 });
			if (full && !full->part && !cancelled()) {
				if (const auto current = session->data().message(itemId)
					; current && current->richPage() == page) {
					current->setFullRichPage(full);
				}
				*resolved = full;
			}
			latch->countDown();
		}).fail([=](const MTP::Error &)
		{
			latch->countDown();
		}).send();
	});

	const auto finished = WaitForDownload(*latch, std::chrono::minutes(1), cancelled)
		== DownloadWaitResult::Completed;

	return finished ? *resolved : nullptr;
}

bool sendRichMessageSync(not_null<Main::Session*> session,
						 const MTPInputRichMessage &richMessage,
						 const Api::SendAction &action,
						 const Fn<bool()> &cancelled) {
	const auto sent = std::make_shared<bool>(false);
	auto latch = std::make_shared<TimedCountDownLatch>(1);

	crl::on_main([=]
	{
		if (cancelled()) {
			return;
		}
		auto sending = action;
		sending.options.suggest = {};
		sending.options.effectId = 0;
		StripEphemeralReply(session, sending.replyTo);
		applyGhostScheduling(session, sending.options);

		const auto peer = sending.history->peer;
		const auto starsPaid = std::min(
			peer->starsPerMessageChecked(),
			sending.options.starsApproved);

		using Flag = MTPmessages_SendMessage::Flag;
		auto sendFlags = MTPmessages_SendMessage::Flags(0)
			| Flag::f_rich_message;
		if (sending.replyTo) {
			sendFlags |= Flag::f_reply_to;
		}
		if (ShouldSendSilent(peer, sending.options)) {
			sendFlags |= Flag::f_silent;
		}
		if (sending.options.scheduled) {
			sendFlags |= Flag::f_schedule_date;
			if (sending.options.scheduleRepeatPeriod) {
				sendFlags |= Flag::f_schedule_repeat_period;
			}
		}
		if (sending.options.sendAs) {
			sendFlags |= Flag::f_send_as;
		}
		if (starsPaid) {
			sendFlags |= Flag::f_allow_paid_stars;
		}

		session->api().request(MTPmessages_SendMessage(
			MTP_flags(sendFlags),
			peer->input(),
			sending.mtpReplyTo(),
			MTP_string(QString()),
			MTP_long(base::RandomValue<uint64>()),
			MTPReplyMarkup(),
			MTPVector<MTPMessageEntity>(),
			MTP_int(sending.options.scheduled),
			MTP_int(sending.options.scheduleRepeatPeriod),
			(sending.options.sendAs
				? sending.options.sendAs->input()
				: MTP_inputPeerEmpty()),
			MTPInputQuickReplyShortcut(),
			MTP_long(0), // effect
			MTP_long(starsPaid),
			Api::SuggestToMTP(sending.options.suggest),
			richMessage
		)).done([=](const MTPUpdates &result)
		{
			session->api().applyUpdates(result);
			*sent = true;
			latch->countDown();
		}).fail([=](const MTP::Error &error)
		{
			LOG(("JelForward: rich message send failed: %1").arg(error.type()));
			latch->countDown();
		}).send();
	});

	const auto finished = WaitForDownload(*latch, std::chrono::minutes(2), cancelled)
		== DownloadWaitResult::Completed;

	return finished && *sent;
}

} // namespace JelSync
