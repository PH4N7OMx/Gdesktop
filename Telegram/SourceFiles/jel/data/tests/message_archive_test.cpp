#include "sqlite_orm.h"

#include <cassert>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

using namespace sqlite_orm;
std::mutex databaseMutex;
#define LOG(message) throw
#include "archive_under_test.h"
#undef LOG

int main() {
	storage.sync_schema();
	auto row = DeletedMessage();
	row.userId = 10;
	row.dialogId = -20;
	row.messageId = 100;
	row.text = "Legacy text";
	addDeletedMessage(row);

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

	const auto page = getDeletedMessages(10, -20, 0, 0, 0, 2, "");
	assert(page.size() == 2 && page.front().messageId == 102);
	assert(page.back().messageId == 101 && page.back().documentType == -1);
	assert(page.back().documentSerialized == row.documentSerialized);
	const auto older = getDeletedMessages(10, -20, 0, 0, 101, 2, "");
	assert(older.size() == 1 && older.front().text == "Legacy text");
	assert(older.front().documentSerialized.empty());
	assert(getDeletedMessages(10, -20, 5, 0, 0, 10, "%_").size() == 1);
	assert(getDeletedMessages(10, -20, 6, 0, 0, 10, "").empty());
	assert(getDeletedMessages(11, -20, 0, 0, 0, 10, "").empty());

	auto edit = EditedMessage();
	static_cast<JelMessageBase&>(edit) = row;
	addEditedMessage(edit);
	edit.documentSerialized[1] = 9;
	addEditedMessage(edit);
	assert(hasRevisions(10, -20, 102));
	assert(!hasRevisions(10, -21, 102));
	assert(!hasRevisions(10, -20, 101));
	const auto latest = getEditedMessages(10, -20, 102, 0, 0, 1);
	assert(latest.size() == 1 && latest.front().documentSerialized[1] == 9);
	const auto first = getEditedMessages(10, -20, 102, 0, latest.front().fakeId, 1);
	assert(first.size() == 1 && first.front().documentSerialized[1] == 1);
	std::cout << "Message archive SQLite checks passed.\n";
}
