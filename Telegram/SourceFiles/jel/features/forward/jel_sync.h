// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "apiwrap.h"
#include "base/flat_map.h"
#include "base/random.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_photo.h"
#include "history/history_item.h"
#include "storage/file_download.h"
#include "storage/file_upload.h"
#include "storage/storage_account.h"
#include "ui/chat/attach/attach_prepare.h"

#include <memory>

namespace Iv {
struct RichPage;
} // namespace Iv

namespace JelSync {

struct UploadedFile
{
	PhotoData *photo = nullptr;
	DocumentData *document = nullptr;
};

QString documentFileName(not_null<DocumentData*> document);
bool onMain(const Fn<bool()> &cancelled, Fn<void()> callback);
int sendMessageSync(
	not_null<Main::Session*> session,
	Api::MessageToSend &&message,
	const Fn<bool()> &cancelled);
int sendDocumentSync(
	not_null<Main::Session*> session,
	Ui::PreparedGroup &group,
	SendMediaType type,
	const Api::SendAction &action,
	const Fn<bool()> &cancelled);
int sendStickerSync(
	not_null<Main::Session*> session,
	Api::MessageToSend &&message,
	not_null<DocumentData*> document,
	const Fn<bool()> &cancelled);
[[nodiscard]] QByteArray loadPhotoSync(
	not_null<Main::Session*> session,
	not_null<PhotoData*> photo,
	Data::FileOrigin origin,
	const Fn<bool()> &cancelled);
[[nodiscard]] QString loadDocumentSync(
	not_null<Main::Session*> session,
	not_null<DocumentData*> document,
	Data::FileOrigin origin,
	const Fn<bool()> &cancelled);
int forwardMessagesSync(
	not_null<Main::Session*> session,
	const MessageIdsList &ids,
	const Api::SendAction &action,
	Data::ForwardOptions options,
	const Fn<bool()> &cancelled);
int sendVoiceSync(
	not_null<Main::Session*> session,
	const QByteArray &data,
	int64_t duration,
	bool video,
	Api::MessageToSend &&message,
	const Fn<bool()> &cancelled);

UploadedFile uploadFileSync(not_null<Main::Session*> session,
							not_null<PeerData*> peer,
							const QString &path,
							SendMediaType type,
							bool forceFile,
							const Fn<bool()> &cancelled,
							const QString &displayName = {},
							const QByteArray &content = {});

std::shared_ptr<const Iv::RichPage> loadFullRichPageSync(
	not_null<Main::Session*> session,
	FullMsgId itemId,
	const Fn<bool()> &cancelled);

bool sendRichMessageSync(not_null<Main::Session*> session,
						 const MTPInputRichMessage &richMessage,
						 const Api::SendAction &action,
						 const Fn<bool()> &cancelled);
} // namespace JelSync
