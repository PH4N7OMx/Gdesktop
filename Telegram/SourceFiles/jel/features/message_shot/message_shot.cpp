// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/features/message_shot/message_shot.h"

#include "qguiapplication.h"

#include "base/weak_ptr.h"

#include <type_traits>
#include "jel/jel_settings.h"
#include "jel/ui/boxes/message_shot_box.h"
#include "jel/utils/telegram_helpers.h"
#include "boxes/abstract_box.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_forum.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "dialogs/ui/dialogs_video_userpic.h"
#include "history/history.h"
#include "history/history_inner_widget.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/view/history_view_element.h"
#include "history/view/media/history_view_media.h"
#include "main/main_session.h"
#include "styles/style_jel_styles.h"
#include "styles/style_chat.h"
#include "styles/style_layers.h"
#include "ui/painter.h"
#include "ui/chat/chat_theme.h"
#include "ui/effects/path_shift_gradient.h"
#include "ui/layers/box_content.h"
#include "window/themes/window_theme.h"
#include "window/section_widget.h"

#include <QtCore/QPointer>
#include <QtCore/QTimer>

namespace JelFeatures::MessageShot {

ShotConfig *config = nullptr;

bool takingShot = false;
bool choosingTheme = false;

void setShotConfig(ShotConfig &config) {
	MessageShot::config = &config;
}

void resetShotConfig() {
	config = nullptr;
}

ShotConfig getShotConfig() {
	return *config;
}

bool ignoreRender(RenderPart part) {
	if (!config) {
		return false;
	}

	const auto &s = JelSettings::getInstance().messageShotSettings();
	return isTakingShot()
		&& ((part == RenderPart::Date && !s.showDate())
			|| (part == RenderPart::Reactions && !s.showReactions())
			|| (part == RenderPart::HeaderDecorations
				&& !s.showHeaderDecorations()));
}

bool isTakingShot() {
	return takingShot;
}

bool setChoosingTheme(bool val) {
	choosingTheme = val;
	return choosingTheme;
}

bool isChoosingTheme() {
	return choosingTheme;
}

class MessageShotDelegate final : public HistoryView::DefaultElementDelegate
{
public:
	MessageShotDelegate(
		not_null<QWidget*> parent,
		not_null<Ui::ChatStyle*> st,
		Fn<void()> update,
		not_null<History*> history,
		HistoryView::ElementChatMode chatMode,
		HistoryView::Context context);

	bool elementAnimationsPaused() override;
	not_null<Ui::PathShiftGradient*> elementPathShiftGradient() override;
	HistoryView::Context elementContext() override;
	bool elementHideReply(not_null<const HistoryView::Element*> view) override;
	HistoryView::ElementChatMode elementChatMode() override;

private:
	const not_null<QWidget*> _parent;
	const std::unique_ptr<Ui::PathShiftGradient> _pathGradient;
	not_null<History*> _history;
	const HistoryView::ElementChatMode _chatMode;
	const HistoryView::Context _context;

};

MessageShotDelegate::MessageShotDelegate(
	not_null<QWidget*> parent,
	not_null<Ui::ChatStyle*> st,
	Fn<void()> update,
	not_null<History*> history,
	HistoryView::ElementChatMode chatMode,
	HistoryView::Context context)
	: _parent(parent)
	  , _pathGradient(HistoryView::MakePathShiftGradient(st, update))
	  , _history(history)
	  , _chatMode(chatMode)
	  , _context(context) {
}

bool MessageShotDelegate::elementAnimationsPaused() {
	return _parent->window()->isActiveWindow();
}

auto MessageShotDelegate::elementPathShiftGradient()
	-> not_null<Ui::PathShiftGradient*> {
	return _pathGradient.get();
}

HistoryView::Context MessageShotDelegate::elementContext() {
	return _context;
}

bool MessageShotDelegate::elementHideReply(not_null<const HistoryView::Element*> view) {
	if (const auto reply = view->data()->Get<HistoryMessageReply>()) {
		const auto replyToPeerId = reply->externalPeerId()
									   ? reply->externalPeerId()
									   : _history->peer->id;

		if (reply->fields().manualQuote) {
			return false;
		} else if (replyToPeerId == _history->peer->id) {
			return _history->asForum() && _history->asForum()->topicFor(reply->messageId());
		}
	}
	return false;
}

HistoryView::ElementChatMode MessageShotDelegate::elementChatMode() {
	return _chatMode;
}

QImage removeEmptySpaceAround(const QImage &original) {
	if (original.isNull()) {
		return {};
	}

	int minX = original.width();
	int minY = original.height();
	int maxX = 0;
	int maxY = 0;

	for (int x = 0; x < original.width(); ++x) {
		for (int y = 0; y < original.height(); ++y) {
			if (qAlpha(original.pixel(x, y)) != 0) {
				minX = std::min(minX, x);
				minY = std::min(minY, y);
				maxX = std::max(maxX, x);
				maxY = std::max(maxY, y);
			}
		}
	}

	if (minX > maxX || minY > maxY) {
		LOG(("Image is fully transparent ?"));
		return {};
	}

	const QRect bounds(minX, minY, maxX - minX + 1, maxY - minY + 1);
	return original.copy(bounds);
}

QImage addPadding(const QImage &original) {
	if (original.isNull()) {
		return {};
	}

	QImage paddedImage(
		original.width() + 2 * st::messageShotPadding * style::DevicePixelRatio(),
		original.height() + 2 * st::messageShotPadding * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied
	);
	paddedImage.setDevicePixelRatio(style::DevicePixelRatio());
	paddedImage.fill(Qt::transparent);

	QPainter painter(&paddedImage);
	painter.drawImage(st::messageShotPadding, st::messageShotPadding, original);
	painter.end();

	return paddedImage;
}

QColor makeDefaultBackgroundColor() {
	if (Window::Theme::IsNightMode()) {
		return st::boxBg->c.lighter(175);
	}

	return st::boxBg->c.darker(110);
}

namespace {

void RenderShot(not_null<QWidget*> box, const ShotConfig &config, const Fn<void(QImage&,bool)>& callback, bool final) {
	const auto controller = config.controller;
	const auto st = config.st;
	auto messages = std::vector<not_null<HistoryItem*>>();
	for (const auto id : config.messageIds) {
		if (const auto item = controller->session().data().message(id)) {
			messages.push_back(item);
		}
	}

	if (messages.empty()) {
		return;
	}

	auto delegate = std::make_shared<MessageShotDelegate>(
		box,
		st.get(),
		[=]
		{
			box->update();
		},
		messages.front()->history(),
		config.chatMode,
		config.context);

	auto createdViews = std::make_shared<std::unordered_map<not_null<HistoryItem*>, std::shared_ptr<HistoryView::Element>>>();
	createdViews->reserve(messages.size());
	for (const auto &message : messages) {
		createdViews->emplace(message, message->createView(delegate.get()));
	}

	auto getView = [createdViews](not_null<HistoryItem*> msg)
	{
		return createdViews->at(msg).get();
	};

	// recalculate blocks
	if (messages.size() > 1) {
		auto currentMsg = messages[0].get();

		for (auto i = 1; i != messages.size(); ++i) {
			const auto nextMsg = messages[i].get();
			if (getView(nextMsg)->isHidden()) {
				getView(nextMsg)->setDisplayDate(false);
			} else {
				const auto viewDate = getView(currentMsg)->dateTime();
				const auto nextDate = getView(nextMsg)->dateTime();
				getView(nextMsg)->setDisplayDate(nextDate.date() != viewDate.date());
				auto attached = getView(nextMsg)->computeIsAttachToPrevious(getView(currentMsg));
				getView(nextMsg)->setAttachToPrevious(attached, getView(currentMsg));
				getView(currentMsg)->setAttachToNext(attached, getView(nextMsg));
				currentMsg = nextMsg;
			}
		}

		getView(messages[messages.size() - 1])->setAttachToNext(false);
	} else {
		getView(messages[0])->setAttachToPrevious(false);
		getView(messages[0])->setAttachToNext(false);
	}

	const auto showBackground = JelSettings::getInstance().messageShotSettings().showBackground();
	auto render = [=, messages = std::move(messages)](bool final)
	{
		takingShot = true;

		// calculate the size of the image
		int width = st::msgMaxWidth
			+ st::boxPadding.left() + st::boxPadding.right();
		int height = 0;

		for (int i = 0; i < messages.size(); i++) {
			const auto &message = messages[i];
			const auto view = getView(message);

			view->itemDataChanged(); // refresh reactions
			height += view->resizeGetHeight(width);
			if (JelSettings::getInstance().messageShotSettings().revealSpoilers()) {
				view->revealSpoilers();
			}
		}

		width *= style::DevicePixelRatio();
		height *= style::DevicePixelRatio();

		// create the image
		QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(style::DevicePixelRatio());
		image.fill(Qt::transparent);

		const auto viewport = QRect(
			0,
			0,
			width / style::DevicePixelRatio(),
			height / style::DevicePixelRatio());

		base::flat_map<not_null<PeerData*>, Ui::PeerUserpicView> userpics;
		base::flat_map<MsgId, Ui::PeerUserpicView> hiddenSenderUserpics;

		QPainter p(&image);
		if (showBackground) {
			Window::SectionWidget::PaintBackground(
				p,
				controller->currentChatTheme(),
				viewport.size(),
				viewport,
				true);
		}

		// draw the messages
		int y = 0;
		for (int i = 0; i < messages.size(); i++) {
			const auto &message = messages[i];
			const auto view = getView(message);

			const auto isSameSenderWithNext = [&] {
				if (i + 1 >= messages.size()) {
					return false;
				}
				const auto &nextMessage = messages[i + 1];
				if (const auto fromCurrent = message->displayFrom()) {
					if (const auto fromNext = nextMessage->displayFrom()) {
						return fromCurrent == fromNext;
					}
					return false;
				}
				const auto infoCurrent = message->displayHiddenSenderInfo();
				const auto infoNext = nextMessage->displayHiddenSenderInfo();
				if (infoCurrent && infoNext) {
					return infoCurrent->name == infoNext->name;
				}
				return false;
			}();

			const auto hasPhoto = view->displayFromPhoto();
			const auto displayUserpic = hasPhoto && !isSameSenderWithNext;

			const auto rect = QRect(0, 0, viewport.width(), view->height());

			auto context = controller->currentChatTheme()->preparePaintContext(
				st.get(),
				viewport.translated(0, -y),
				rect,
				rect,
				true);

			p.translate(0, y);
			view->draw(p, context);
			p.translate(0, -y);

			if (displayUserpic) {
				const auto picX = st::msgMargin.left();
				const auto picY = y + view->height() - st::msgPhotoSize;

				if (const auto from = message->displayFrom()) {
					Dialogs::Ui::PaintUserpic(
						p,
						from,
						nullptr,
						userpics[from],
						picX,
						picY,
						viewport.width(),
						st::msgPhotoSize,
						context.paused);
				} else if (const auto info = message->displayHiddenSenderInfo()) {
					if (info->customUserpic.empty()) {
						info->emptyUserpic.paintCircle(
							p,
							picX,
							picY,
							viewport.width(),
							st::msgPhotoSize);
					}
				}
			}

			y += view->height();
		}

		p.end();
		takingShot = false;

		auto result = showBackground
			? std::move(image)
			: addPadding(removeEmptySpaceAround(image));
		callback(result, final);
	};

	render(final);
}

} // namespace

void Make(
		not_null<Ui::RpWidget*> box,
		const ShotConfig &config,
		const Fn<void(QImage&, bool)> &callback) {
	const auto guardedBox = QPointer<Ui::RpWidget>(box.get());
	const auto controller = base::make_weak(config.controller.get());
	const auto render = [=](bool final) {
		if (guardedBox && controller) {
			RenderShot(guardedBox.data(), config, callback, final);
		}
	};
	auto messages = std::vector<not_null<HistoryItem*>>();
	for (const auto id : config.messageIds) {
		if (const auto item = config.controller->session().data().message(id)) {
			messages.push_back(item);
		}
	}
	if (messages.empty()) {
		return;
	}
	struct MediaPreload {
		std::vector<std::shared_ptr<Data::PhotoMedia>> photos;
		std::vector<std::shared_ptr<Data::DocumentMedia>> documents;
	};
	auto preload = std::make_shared<MediaPreload>();

	for (const auto &message : messages) {
		if (!message->media()) continue;
		const auto origin = Data::FileOrigin(message->fullId());
		if (const auto photo = message->media()->photo()) {
			auto media = photo->activeMediaView()
				? photo->activeMediaView()
				: photo->createMediaView();
			if (!media->loaded()) {
				photo->load(origin, LoadFromCloudOrLocal, false);
			}
			preload->photos.push_back(std::move(media));
		} else if (const auto document = message->media()->document()) {
			if (document->hasThumbnail()) {
				auto media = document->activeMediaView()
					? document->activeMediaView()
					: document->createMediaView();
				if (!media->thumbnail()) {
					document->loadThumbnail(origin);
				}
				preload->documents.push_back(std::move(media));
			}
		}
	}
	if (preload->documents.empty() && preload->photos.empty()) {
		render(true);
		return;
	}
	render(false);
	const auto lifetime = std::make_shared<rpl::lifetime>();
	box->lifetime().add([=] { lifetime->destroy(); });
	const auto finished = std::make_shared<bool>(false);
	config.controller->session().data().sessionDataAboutToBeCleared(
	) | rpl::on_next([=] {
		*finished = true;
		lifetime->destroy();
	}, *lifetime);
	const auto finish = [=] {
		if (*finished) {
			return;
		}
		*finished = true;
		lifetime->destroy();
		render(true);
	};
	const auto ready = [=] {
		for (const auto &media : preload->photos) {
			if (!media->loaded()) {
				return false;
			}
		}
		for (const auto &media : preload->documents) {
			if (!media->thumbnail()) {
				return false;
			}
		}
		return true;
	};
	config.controller->session().downloaderTaskFinished(
	) | rpl::filter(ready) | rpl::take(1) | rpl::on_next([=] {
		if (guardedBox) {
			QTimer::singleShot(0, guardedBox.data(), finish);
		}
	}, *lifetime);
	QTimer::singleShot(ready() ? 0 : 3000, box.get(), finish);
}

namespace {

// 🥀🥀🥀

std::shared_ptr<Ui::ChatStyle> BuildShotChatStyle(
		not_null<Window::SessionController*> controller) {
	return std::make_shared<Ui::ChatStyle>(controller->chatStyle());
}

template <typename ResolveMessage>
void ShowMessageShotBox(
		ResolveMessage resolveMessage,
		not_null<Window::SessionController*> controller,
		const MessageIdsList &ids,
		HistoryView::ElementChatMode chatMode,
		HistoryView::Context context,
		Fn<void()> clearSelected) {
	auto messages = MessageIdsList();
	messages.reserve(ids.size());
	for (const auto item : ids) {
		if (const auto message = resolveMessage(item)) {
			messages.push_back(message->fullId());
		}
	}
	if (messages.empty()) {
		return;
	}

	const JelFeatures::MessageShot::ShotConfig config = {
		controller,
		BuildShotChatStyle(controller),
		messages,
		chatMode,
		context,
	};
	auto box = Box<MessageShotBox>(config);
	const auto raw = box.data();
	raw->boxClosing() | rpl::on_next([=]
	{
		if (raw->tookShot()) clearSelected();
	}, raw->lifetime());
	Ui::show(std::move(box));
}

template <typename Widget, typename GetIds>
void WrapperImpl(
		not_null<Widget*> widget,
		GetIds getIds,
		Fn<void()> clearSelected) {
	const auto items = getIds(widget);
	if (items.empty()) {
		return;
	}

	const auto session = &widget->session();
	const auto controller = widget->session().tryResolveWindow();
	if (!controller) {
		return;
	}

	const auto context = [&] {
		if constexpr (std::is_same_v<Widget, HistoryInner>) {
			return HistoryView::Context::History;
		} else {
			return widget->elementContext();
		}
	}();
	ShowMessageShotBox(
		[=](const auto item) { return session->data().message(item); },
		controller,
		items,
		widget->elementChatMode(),
		context,
		std::move(clearSelected));
}

}

void Wrapper(not_null<HistoryView::ListWidget*> widget, Fn<void()> clearSelected) {
	WrapperImpl(
		widget,
		[](const auto widget) { return widget->getSelectedIds(); },
		std::move(clearSelected));
}

void Wrapper(not_null<HistoryInner*> widget, Fn<void()> clearSelected) {
	WrapperImpl(
		widget,
		[](const auto widget) { return widget->getSelectedItems(); },
		std::move(clearSelected));
}

}
