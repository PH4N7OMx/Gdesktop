// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "jel/data/entities.h"

class HistoryItem;
class MTPDpoll;
class PeerData;
struct HistoryMessageEdition;

namespace JelMessages {

[[nodiscard]] JelArchiveKey archiveKey(not_null<PeerData*> peer);

void saveBeforeEdit(not_null<HistoryItem*> item, const HistoryMessageEdition &edit);
void saveBeforeListChange(not_null<HistoryItem*> item);
void saveBeforePollUpdate(not_null<HistoryItem*> item, const MTPDpoll &poll);
[[nodiscard]] std::vector<JelMessageBase> getEditedMessages(
	JelArchiveKey key,
	ID messageId,
	ID minId,
	ID maxId,
	int totalLimit);
bool hasRevisions(not_null<PeerData*> peer, MsgId messageId);
bool hasRevisions(not_null<HistoryItem*> item);

void addDeletedMessage(not_null<HistoryItem*> item);
[[nodiscard]] std::vector<JelMessageBase> getDeletedMessages(
	JelArchiveKey key,
	ID topicId,
	ID minId,
	ID maxId,
	int totalLimit,
	const QString &searchQuery = QString());
bool hasDeletedMessages(not_null<PeerData*> peer, ID topicId);
[[nodiscard]] bool removeDeletedMessage(not_null<HistoryItem*> item);
[[nodiscard]] bool clearDeletedMessages(not_null<PeerData*> peer, ID topicId);

}
