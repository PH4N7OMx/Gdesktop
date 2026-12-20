// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/features/ghost/ghost_actions.h"

#include "apiwrap.h"
#include "jel/jel_settings.h"
#include "jel/jel_worker.h"
#include "base/unixtime.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/components/ephemeral_messages.h"
#include "data/data_channel.h"
#include "data/data_forum.h"
#include "data/data_forum_topic.h"
#include "data/data_histories.h"
#include "data/data_replies_list.h"
#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_unread_things.h"
#include "main/main_session.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

void readMentions(base::weak_ptr<Data::Thread> weakThread) {
	const auto thread = weakThread.get();
	if (!thread) {
		return;
	}
	const auto peer = thread->peer();
	const auto topic = thread->asTopic();
	const auto rootId = topic ? topic->rootId() : 0;
	using Flag = MTPmessages_ReadMentions::Flag;
	peer->session().api().request(MTPmessages_ReadMentions(
		MTP_flags(rootId ? Flag::f_top_msg_id : Flag()),
		peer->input(),
		MTP_int(rootId)
	)).done([=](const MTPmessages_AffectedHistory &result)
	{
		const auto offset = peer->session().api().applyAffectedHistory(
			peer,
			result);
		if (offset > 0) {
			readMentions(weakThread);
		} else if (weakThread) {
			peer->owner().history(peer)->clearUnreadMentionsFor(rootId);
		}
	}).send();
}

void readReactions(base::weak_ptr<Data::Thread> weakThread) {
	const auto thread = weakThread.get();
	if (!thread) {
		return;
	}
	const auto topic = thread->asTopic();
	const auto sublist = thread->asSublist();
	const auto peer = thread->peer();
	const auto rootId = topic ? topic->rootId() : 0;
	using Flag = MTPmessages_ReadReactions::Flag;
	peer->session().api().request(MTPmessages_ReadReactions(
		MTP_flags((rootId ? Flag::f_top_msg_id : Flag(0))
			| (sublist ? Flag::f_saved_peer_id : Flag(0))),
		peer->input(),
		MTP_int(rootId),
		sublist ? sublist->sublistPeer()->input() : MTPInputPeer()
	)).done([=](const MTPmessages_AffectedHistory &result)
	{
		const auto offset = peer->session().api().applyAffectedHistory(
			peer,
			result);
		if (offset > 0) {
			readReactions(weakThread);
		} else if (weakThread) {
			peer->owner().history(peer)->clearUnreadReactionsFor(rootId, weakThread->asSublist());
		}
	}).send();
}

void MarkAsReadThread(not_null<Data::Thread*> thread, JelReadTarget target) {
	const auto server = (target == JelReadTarget::Server);
	const auto readHistoryNative = [=](not_null<History*> history) {
		using Mode = Data::Histories::ReadMode;
		history->owner().histories().readInbox(
			history,
			server ? Mode::Server : Mode::Local);
	};

	if (thread->chatListBadgesState().unread) {
		if (const auto forum = thread->asForum()) {
			forum->enumerateTopics([=](not_null<Data::ForumTopic*> topic) {
				MarkAsReadThread(topic, target);
			});
		} else if (const auto topic = thread->asTopic()) {
			topic->replies()->markReadTillEnd(topic->lastKnownServerMessageId(), server);
		} else if (const auto history = thread->asHistory()) {
			readHistoryNative(history);
			if (const auto migrated = history->migrateSibling()) {
				readHistoryNative(migrated);
			}
		}
	}

	if (!server) {
		const auto topic = thread->asTopic();
		const auto root = topic ? topic->rootId() : MsgId();
		const auto history = thread->peer()->owner().history(thread->peer());
		if (thread->unreadMentions().has()) {
			history->clearUnreadMentionsFor(root);
		}
		if (thread->unreadReactions().has()) {
			history->clearUnreadReactionsFor(root, thread->asSublist());
		}
		return;
	}
	if (thread->unreadMentions().has()) {
		readMentions(base::make_weak(thread));
	}

	if (thread->unreadReactions().has()) {
		readReactions(base::make_weak(thread));
	}

	JelWorker::markAsOnline(&thread->session());
}

} // namespace

void MarkAsReadChatList(not_null<Dialogs::MainList*> list, JelReadTarget target) {
	auto mark = std::vector<not_null<History*>>();
	for (const auto &row : list->indexed()->all()) {
		if (const auto history = row->history()) {
			mark.push_back(history);
		}
	}
	for (const auto history : mark) {
		MarkAsReadThread(history, target);
	}
}

void readHistory(not_null<HistoryItem*> message) {
	const auto history = message->history();
	const auto tillId = message->id;

	history->session().data().histories()
		.sendRequest(history,
					 Data::Histories::RequestType::ReadInbox,
					 [=](Fn<void()> finish)
					 {
						 if (const auto channel = history->peer->asChannel()) {
							 return history->session().api().request(MTPchannels_ReadHistory(
								 channel->inputChannel(),
								 MTP_int(tillId)
							 )).done([=]
							 {
								 JelWorker::markAsOnline(&history->session());
								 finish();
							 }).fail([=]
							 {
								 finish();
							 }).send();
						 }

						 return history->session().api().request(MTPmessages_ReadHistory(
							 history->peer->input(),
							 MTP_int(tillId)
						 )).done([=](const MTPmessages_AffectedMessages &result)
						 {
							 history->session().api().applyAffectedMessages(history->peer, result);
							 JelWorker::markAsOnline(&history->session());
							 finish();
						 }).fail([=]
						 {
							 finish();
						 }).send();
					 });

	if (history->unreadMentions().has()) {
		readMentions(history->asThread());
	}

	if (history->unreadReactions().has()) {
		readReactions(history->asThread());
	}
}

void markReadAfterAction(not_null<History*> history) {
	const auto &ghost = JelSettings::ghost(&history->session());
	if (ghost.sendReadMessages() || !ghost.markReadAfterAction()) {
		return;
	}
	if (const auto last = history->lastServerMessage()) {
		readHistory(last);
	}
}

int getScheduleTime(int64 sumSize) {
	auto time = 12;
	time += (int) std::ceil(std::max(6.0, std::ceil(sumSize / 1024.0 / 1024.0 * 0.7))) + 1;
	return time;
}

void applyGhostScheduling(
		not_null<Main::Session*> session,
		Api::SendOptions &options,
		int delaySeconds) {
	const auto &ghost = JelSettings::ghost(session);
	if (ghost.isUseScheduledMessages() && !options.scheduled) {
		const auto delay = Core::App().settings().proxy().isEnabled()
			? (delaySeconds * 6 + 4) / 5 //ceil(delaySeconds * 1.2)
			: delaySeconds;
		options.scheduled = base::unixtime::now() + delay;
	}
}

void applyGhostScheduling(
		Api::SendAction &action,
		const QString &text,
		int delaySeconds) {
	const auto history = action.history;
	const auto session = &history->session();
	const auto replyTo = action.replyTo.messageId
		? session->data().message(action.replyTo.messageId)
		: nullptr;
	if ((replyTo && replyTo->isEphemeral())
		|| session->ephemeralMessages().hasEphemeralCommand(
			history->peer,
			text)) {
		return;
	}
	applyGhostScheduling(session, action.options, delaySeconds);
}
