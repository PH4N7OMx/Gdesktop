// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/ui/peer_badges.h"

#include "lang_auto.h"
#include "jel/ui/boxes/donate_info_box.h"
#include "jel/ui/toasts.h"
#include "jel/utils/peer_lookup.h"
#include "core/application.h"
#include "data/data_peer.h"
#include "lang/lang_text_entity.h"
#include "main/main_session.h"
#include "styles/style_jel_styles.h"
#include "styles/style_info.h"
#include "ui/layers/generic_box.h"
#include "ui/toast/toast.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

namespace {

class BadgeToastIcon final : public Ui::RpWidget {
public:
	BadgeToastIcon(
		QWidget *parent,
		not_null<PeerData*> peer,
		Info::Profile::Badge::Content content);

private:
	void updateInnerGeometry();

	Info::Profile::Badge _badge;

};

BadgeToastIcon::BadgeToastIcon(
	QWidget *parent,
	not_null<PeerData*> peer,
	Info::Profile::Badge::Content content)
: Ui::RpWidget(parent)
, _badge(
	this,
	st::infoPeerBadge,
	&peer->session(),
	rpl::single(content),
	nullptr,
	[] { return false; },
	0,
	Info::Profile::BadgeType::Extera
		| Info::Profile::BadgeType::ExteraSupporter
		| Info::Profile::BadgeType::ExteraCustom) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	_badge.setOverrideStyle(&st::exteraBadgeToastBadge);
	_badge.updated() | rpl::on_next([=] {
		updateInnerGeometry();
	}, lifetime());
	updateInnerGeometry();
}

void BadgeToastIcon::updateInnerGeometry() {
	const auto widget = _badge.widget();
	const auto size = widget ? widget->size() : QSize();
	resize(size.width(), size.height());
	if (widget) {
		widget->moveToLeft(0, 0);
	}
}

[[nodiscard]] object_ptr<Ui::RpWidget> MakeBadgeToastIcon(
		not_null<PeerData*> peer,
		Info::Profile::Badge::Content content) {
	return (content.badge == Info::Profile::BadgeType::None)
		? object_ptr<Ui::RpWidget>(nullptr)
		: object_ptr<BadgeToastIcon>(nullptr, peer, content);
}

} // namespace

bool isExteraPeer(ID peerId) {
	return RCManager::getInstance().developers().contains(peerId) || RCManager::getInstance().channels().
		contains(peerId);
}

bool isSupporterPeer(ID peerId) {
	return RCManager::getInstance().supporters().contains(peerId) || RCManager::getInstance().supporterChannels().
		contains(peerId);
}

bool isCustomBadgePeer(ID peerId) {
	return RCManager::getInstance().supporterCustomBadges().contains(peerId);
}

CustomBadge getCustomBadge(ID peerId) {
	const auto &badges = RCManager::getInstance().supporterCustomBadges();
	if (const auto it = badges.find(peerId); it != badges.end()) {
		return it->second;
	}
	return {};
}

[[nodiscard]] Info::Profile::Badge::Content ComputeExteraBadgeContent(
		not_null<PeerData*> peer) {
	if (isCustomBadgePeer(getBareID(peer))) {
		return Info::Profile::Badge::Content{
			.badge = Info::Profile::BadgeType::ExteraCustom,
			.emojiStatusId = getCustomBadge(getBareID(peer)).emojiStatusId,
		};
	} else if (isExteraPeer(getBareID(peer))) {
		return Info::Profile::Badge::Content{
			.badge = Info::Profile::BadgeType::Extera,
		};
	} else if (isSupporterPeer(getBareID(peer))) {
		return Info::Profile::Badge::Content{
			.badge = Info::Profile::BadgeType::ExteraSupporter,
		};
	}
	return {};
}

rpl::producer<Info::Profile::Badge::Content> ExteraBadgeTypeFromPeer(not_null<PeerData*> peer) {
	return rpl::single(ComputeExteraBadgeContent(peer));
}

Fn<void()> badgeClickHandler(not_null<PeerData*> peer) {
	return [=]
	{
		const auto badge = ComputeExteraBadgeContent(peer);
		const auto isCustomBadge = isCustomBadgePeer(getBareID(peer));
		const auto isExtera = isExteraPeer(getBareID(peer));
		const auto isSupporter = isSupporterPeer(getBareID(peer));

		TextWithEntities text;
		if (isCustomBadge) {
			const auto custom = getCustomBadge(getBareID(peer));
			text = custom.text.isEmpty()
					   ? (isExtera
							  ? tr::jel_DeveloperPopup(
								  tr::now,
								  lt_item,
								  TextWithEntities{peer->name()},
								  tr::rich)
							  : tr::jel_SupporterPopup(
								  tr::now,
								  lt_item,
								  TextWithEntities{peer->name()},
								  tr::rich))
					   : tr::rich(custom.text);
		} else if (isExtera) {
			text = peer->isUser()
					   ? tr::jel_DeveloperPopup(
						   tr::now,
						   lt_item,
						   TextWithEntities{peer->name()},
						   tr::rich)
					   : tr::jel_OfficialResourcePopup(
						   tr::now,
						   lt_item,
						   TextWithEntities{peer->name()},
						   tr::rich);
		} else if (isSupporter) {
			text = tr::jel_SupporterPopup(
				tr::now,
				lt_item,
				TextWithEntities{peer->name()},
				tr::rich);
		} else {
			return;
		}

		auto config = Ui::Toast::Config{
			.text = text,
			.iconContent = MakeBadgeToastIcon(peer, badge),
			.st = &st::exteraBadgeToast,
			.adaptive = true,
			.duration = 3 * crl::time(1000),
		};
		if (badge.badge == Info::Profile::BadgeType::ExteraSupporter) {
			Jel::Ui::ShowToastWithAction(
				std::move(config),
				tr::lng_collectible_learn_more(tr::now),
				[=] {
					const auto window = Core::App().activeWindow();
					const auto controller = window
						? window->sessionController()
						: nullptr;
					if (!controller) {
						return;
					}
					controller->show(Box(Ui::FillDonateInfoBox, controller));
					window->activate();
				});
		} else {
			Ui::Toast::Show(std::move(config));
		}
	};
}
