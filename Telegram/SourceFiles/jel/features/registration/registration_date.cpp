// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/features/registration/registration_date.h"

#include "apiwrap.h"
#include "lang_auto.h"
#include "jel/utils/account_info.h"
#include "jel/utils/peer_lookup.h"
#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "lang/lang_text_entity.h"
#include "main/main_session.h"

namespace {

struct RegDateAnchor {
	uint64 id;
	int year;
	int month;
	int day;
};

static const RegDateAnchor kRegDateAnchors[] = {
	{ 0ULL, 2013, 8, 14 },
	{ 100000ULL, 2013, 10, 1 },
	{ 1000000ULL, 2013, 12, 20 },
	{ 10000000ULL, 2014, 11, 15 },
	{ 50000000ULL, 2015, 7, 20 },
	{ 100000000ULL, 2015, 12, 25 },
	{ 200000000ULL, 2016, 9, 1 },
	{ 300000000ULL, 2017, 4, 1 },
	{ 400000000ULL, 2017, 11, 1 },
	{ 500000000ULL, 2018, 2, 15 },
	{ 600000000ULL, 2018, 7, 15 },
	{ 700000000ULL, 2018, 12, 15 },
	{ 800000000ULL, 2019, 5, 15 },
	{ 900000000ULL, 2019, 8, 15 },
	{ 1000000000ULL, 2019, 12, 31 },
	{ 1200000000ULL, 2020, 6, 15 },
	{ 1400000000ULL, 2020, 11, 15 },
	{ 1600000000ULL, 2021, 3, 15 },
	{ 1800000000ULL, 2021, 5, 15 },
	{ 2000000000ULL, 2021, 9, 15 },
	{ 5000000000ULL, 2022, 2, 1 },
	{ 5341014808ULL, 2022, 5, 16 },
	{ 5500000000ULL, 2022, 6, 15 },
	{ 6000000000ULL, 2023, 1, 15 },
	{ 6500000000ULL, 2023, 6, 15 },
	{ 7000000000ULL, 2023, 12, 15 },
	{ 7500000000ULL, 2024, 6, 15 },
	{ 8000000000ULL, 2025, 1, 15 },
	{ 8500000000ULL, 2025, 8, 15 },
	{ 9000000000ULL, 2026, 2, 15 },
};

static QDate estimateUserRegistrationDate(uint64 id) {
	const auto count = sizeof(kRegDateAnchors) / sizeof(kRegDateAnchors[0]);
	if (id <= kRegDateAnchors[0].id) {
		return QDate(kRegDateAnchors[0].year, kRegDateAnchors[0].month, kRegDateAnchors[0].day);
	}
	if (id >= kRegDateAnchors[count - 1].id) {
		return QDate(kRegDateAnchors[count - 1].year, kRegDateAnchors[count - 1].month, kRegDateAnchors[count - 1].day);
	}
	for (size_t i = 0; i < count - 1; ++i) {
		if (id >= kRegDateAnchors[i].id && id <= kRegDateAnchors[i + 1].id) {
			const auto d1 = QDate(kRegDateAnchors[i].year, kRegDateAnchors[i].month, kRegDateAnchors[i].day);
			const auto d2 = QDate(kRegDateAnchors[i + 1].year, kRegDateAnchors[i + 1].month, kRegDateAnchors[i + 1].day);
			const auto daysBetween = d1.daysTo(d2);
			const double ratio = double(id - kRegDateAnchors[i].id) / double(kRegDateAnchors[i + 1].id - kRegDateAnchors[i].id);
			return d1.addDays(qRound(daysBetween * ratio));
		}
	}
	return QDate();
}

static TextWithEntities appendTextWithEntities(TextWithEntities first, const TextWithEntities &second) {
	if (second.empty()) {
		return first;
	}
	if (first.empty()) {
		return second;
	}
	const auto firstLen = first.text.length();
	first.text += "\n" + second.text;
	for (const auto &entity : second.entities) {
		first.entities.push_back(EntityInText(
			entity.type(),
			entity.offset() + firstLen + 1,
			entity.length(),
			entity.data()));
	}
	return first;
}

TextWithEntities formatJoinDateText(
		not_null<UserData*> user,
		const QString &chatName,
		const QString &date) {
	return user->isSelf()
		? tr::jel_JoinDateSelfInChat(
			tr::now,
			lt_item1, tr::bold(chatName),
			lt_item2, TextWithEntities{ date },
			tr::rich)
		: tr::jel_JoinDateUserInChat(
			tr::now,
			lt_item1, tr::bold(user->name()),
			lt_item2, tr::bold(chatName),
			lt_item3, TextWithEntities{ date },
			tr::rich);
}

void getUserRegistrationDate(not_null<UserData*> user, Fn<void(TextWithEntities)> callback, PeerData *contextPeer) {
	Jel::AccountInfo::Observe(user);
	const auto confirmed = Jel::AccountInfo::KnownRegistration(user);
	const auto localEstimate = confirmed.isValid()
		? QDate() : Jel::AccountInfo::EstimateRegistration(user);
	const auto date = confirmed.isValid()
		? confirmed
		: localEstimate.isValid()
		? localEstimate
		: estimateUserRegistrationDate(getBareID(user));
	auto formattedDate = langMonthOfYearFull(date.month(), date.year());
	if (formattedDate.size() >= 3
		&& formattedDate.endsWith(u"г."_q)
		&& formattedDate.at(formattedDate.size() - 3).isSpace()) {
		formattedDate.chop(2);
		formattedDate += u"года"_q;
	}

	TextWithEntities regResult;
	if (confirmed.isValid() && user->isSelf()) {
		regResult = tr::jel_CreationDateSelfConfirmed(
			tr::now, lt_item, TextWithEntities{ formattedDate }, tr::rich);
	} else if (confirmed.isValid()) {
		regResult = tr::jel_CreationDateUserConfirmed(
			tr::now, lt_item1, TextWithEntities{ user->name() },
			lt_item2, TextWithEntities{ formattedDate }, tr::rich);
	} else if (user->isSelf()) {
		regResult = tr::jel_CreationDateSelfApproximately(
			tr::now, lt_item, TextWithEntities{ formattedDate }, tr::rich);
	} else {
		regResult = tr::jel_CreationDateUserApproximately(
			tr::now, lt_item1, TextWithEntities{ user->name() },
			lt_item2, TextWithEntities{ formattedDate }, tr::rich);
	}

	if (formattedDate.endsWith(QChar('.'))
		&& regResult.text.endsWith(u".."_q)) {
		regResult.text.chop(1);
		for (auto &entity : regResult.entities) {
			entity.updateTextEnd(regResult.text.size());
		}
	}

	if (contextPeer && contextPeer != user
		&& &contextPeer->session() == &user->session()) {
		if (const auto channel = contextPeer->asChannel()) {
			if (user->isSelf()) {
				if (channel->inviteDate) {
					const auto joinDateFormatted = langDayOfMonthFull(base::unixtime::parse(channel->inviteDate).date());
					const auto joinText = formatJoinDateText(user, channel->name(), joinDateFormatted);
					regResult = appendTextWithEntities(regResult, joinText);
				}
				if (callback) {
					callback(regResult);
				}
				return;
			} else {
				user->session().api().request(MTPchannels_GetParticipant(
					channel->inputChannel(),
					user->input()
				)).done([=](const MTPchannels_ChannelParticipant &result) {
					auto finalResult = regResult;
					result.match([&](const MTPDchannels_channelParticipant &data) {
						channel->owner().processUsers(data.vusers());

						TimeId joinDate = 0;
						data.vparticipant().match([&](const MTPDchannelParticipant &p) {
							joinDate = p.vdate().v;
						}, [&](const MTPDchannelParticipantSelf &p) {
							joinDate = p.vdate().v;
						}, [&](const MTPDchannelParticipantAdmin &p) {
							joinDate = p.vdate().v;
						}, [&](const MTPDchannelParticipantCreator &) {
							joinDate = channel->date;
						}, [&](const auto &) {
						});

						if (joinDate > 0) {
							const auto joinDateFormatted = langDayOfMonthFull(base::unixtime::parse(joinDate).date());
							const auto joinText = formatJoinDateText(user, channel->name(), joinDateFormatted);
							finalResult = appendTextWithEntities(finalResult, joinText);
						}
					});
					if (callback) {
						callback(finalResult);
					}
				}).fail([=] {
					if (callback) {
						callback(regResult);
					}
				}).send();
				return;
			}
		}
	}

	if (callback) {
		callback(regResult);
	}
}

void getChannelJoinOrCreateDate(not_null<ChannelData*> channel, Fn<void(TextWithEntities)> callback) {
	TextWithEntities result;

	if (channel->inviteDate) {
		const auto formattedDate = langDayOfMonthFull(base::unixtime::parse(channel->inviteDate).date());
		result = tr::jel_JoinDateChat(
			tr::now,
			lt_item1,
			TextWithEntities{channel->name()},
			lt_item2,
			TextWithEntities{formattedDate},
			tr::rich
		);
	} else if (channel->date) {
		const auto formattedDate = langDayOfMonthFull(base::unixtime::parse(channel->date).date());
		result = tr::jel_CreationDateChat(
			tr::now,
			lt_item1,
			TextWithEntities{channel->name()},
			lt_item2,
			TextWithEntities{formattedDate},
			tr::rich
		);
	}

	if (callback) {
		callback(result);
	}
}

void getChatCreateDate(not_null<ChatData*> chat, Fn<void(TextWithEntities)> callback) {
	TextWithEntities result;

	if (chat->date) {
		const auto formattedDate = langDayOfMonthFull(base::unixtime::parse(chat->date).date());
		result = tr::jel_CreationDateChat(
			tr::now,
			lt_item1,
			TextWithEntities{chat->name()},
			lt_item2,
			TextWithEntities{formattedDate},
			tr::rich
		);
	}

	if (callback) {
		callback(result);
	}
}

} // namespace

void getRegistrationDate(not_null<PeerData*> peer, Fn<void(TextWithEntities)> callback, PeerData *contextPeer) {
	if (const auto user = peer->asUser()) {
		getUserRegistrationDate(user, callback, contextPeer);
	} else if (const auto channel = peer->asChannel()) {
		getChannelJoinOrCreateDate(channel, callback);
	} else if (const auto chat = peer->asChat()) {
		getChatCreateDate(chat, callback);
	} else {
		if (callback) {
			callback(TextWithEntities{});
		}
	}
}
