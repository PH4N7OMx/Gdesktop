#include <cassert>
#include <iostream>
#include <string>

#define LOG(message) std::cerr << ex.what() << '\n'
#include "archive_under_test.h"
#undef LOG

using namespace JelDatabase;

constexpr auto kChannel = JelArchiveKey{ 10, -20, (0x82LL << 48) | 20 };
constexpr auto kChat = JelArchiveKey{ 10, -20, (0x81LL << 48) | 20 };
constexpr auto kOtherChat = JelArchiveKey{ 10, -21, (0x81LL << 48) | 21 };
constexpr auto kOtherAccount = JelArchiveKey{ 11, -20, kChannel.peerId };

void Save() {
	auto row = DeletedMessage();
	row.userId = kChannel.userId;
	row.dialogId = kChannel.dialogId;
	row.peerId = 20;
	row.messageId = 100;
	row.text = "Legacy text";
	addDeletedMessage(row);

	row.peerId = kChannel.peerId;
	row.messageId = 101;
	row.topicId = 5;
	row.documentType = -1;
	row.documentSerialized = { 0, 1, 2, 0, 4, 0, 5, 0 };
	row.text = "Article 100%_complete";
	addDeletedMessage(row);
	row.messageId = 102;
	row.documentType = -2;
	row.text = "Photo";
	addDeletedMessage(row);

	auto edit = EditedMessage();
	static_cast<JelMessageBase&>(edit) = row;
	addEditedMessage(edit);
	edit.documentSerialized[1] = 9;
	addEditedMessage(edit);

	row.userId = kOtherAccount.userId;
	addDeletedMessage(row);
	row.userId = kOtherChat.userId;
	row.dialogId = kOtherChat.dialogId;
	row.peerId = kOtherChat.peerId;
	addDeletedMessage(row);
	row.dialogId = kChat.dialogId;
	row.peerId = kChat.peerId;
	row.text = "Same bare ID, different peer type";
	addDeletedMessage(row);
}

void CheckRestart() {
	const auto page = getDeletedMessages(kChannel, 0, 0, 0, 2);
	assert(page.size() == 2 && page.front().messageId == 102);
	assert(page.back().messageId == 101 && page.back().documentType == -1);
	const auto payload = std::vector<char>{ 0, 1, 2, 0, 4, 0, 5, 0 };
	assert(page.back().documentSerialized == payload);
	const auto older = getDeletedMessages(kChannel, 0, 0, 101, 2);
	assert(older.size() == 1 && older.front().text == "Legacy text");
	assert(older.front().documentSerialized.empty());
	assert(getDeletedMessages(kChannel, 5, 0, 0, 10, "%_").size() == 1);
	assert(getDeletedMessages(kChannel, 6, 0, 0, 10).empty());
	assert(getDeletedMessages(kOtherAccount, 0, 0, 0, 10).size() == 1);
	assert(getDeletedMessages(kChannel, 5, 0, 0, 10, "Same").empty());
	assert(getDeletedMessages(kChat, 5, 0, 0, 10, "Same").size() == 1);

	assert(hasRevisions(kChannel, 102));
	assert(!hasRevisions(kOtherAccount, 102));
	assert(!hasRevisions(kOtherChat, 102));
	assert(!hasRevisions(kChat, 102));
	assert(!hasRevisions(kChannel, 101));
	const auto latest = getEditedMessages(kChannel, 102, 0, 0, 1);
	assert(latest.size() == 1 && latest.front().documentSerialized[1] == 9);
	const auto first = getEditedMessages(kChannel, 102, 0, latest.front().fakeId, 1);
	assert(first.size() == 1 && first.front().documentSerialized[1] == 1);
}

int main(int argc, char *argv[]) {
	assert(argc == 2);
	const auto mode = std::string(argv[1]);
	if (mode == "copy") {
		CopyLegacyDatabase("archive.db", "snapshot.db");
		return 0;
	}
	initialize();
	if (mode == "unavailable") {
		assert(!databaseReady);
		assert(!clearDeletedMessages(kChannel, 0));
		return 0;
	}
	assert(databaseReady);
	if (mode == "save") {
		Save();
	} else if (mode == "restart") {
		CheckRestart();
	} else if (mode == "migrate") {
		CheckRestart();
		assert(getById({ 0, 1, 2 }).text == "legacy");
	} else if (mode == "denied") {
		assert(!clearDeletedMessages(kChannel, 5));
		assert(!removeDeletedMessage(kChannel, 100));
		CheckRestart();
	} else if (mode == "cleanup") {
		assert(clearDeletedMessages(kChannel, 5));
		assert(!hasDeletedMessages(kChannel, 5));
		assert(hasDeletedMessages(kChannel, 0));
		assert(removeDeletedMessage(kChannel, 100));
		assert(!hasDeletedMessages(kChannel, 0));
		assert(hasDeletedMessages(kChat, 5));
		assert(hasDeletedMessages(kOtherAccount, 5));
		assert(hasDeletedMessages(kOtherChat, 5));
		assert(hasRevisions(kChannel, 102));
	} else {
		assert(false);
	}
}
