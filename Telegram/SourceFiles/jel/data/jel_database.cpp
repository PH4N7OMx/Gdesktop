// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/data/jel_database.h"

#include "jel/libs/sqlite/sqlite_orm.h"

#include <algorithm>
#include <array>
#include <mutex>
#include <stdexcept>
#include <QFile>
#include <QTemporaryDir>

namespace JelDatabase {
namespace {

using namespace sqlite_orm;

struct SchemaVersion {
	int id = 1;
	int version = 0;
};

std::mutex databaseMutex;
bool databaseReady = false;

auto database = make_storage(
	"./tdata/jeldata.db",
	make_table<SchemaVersion>(
		"SchemaVersion",
		make_column("id", &SchemaVersion::id, primary_key()),
		make_column("version", &SchemaVersion::version)
	),
	make_index("idx_deleted_message_userId_dialogId_messageId",
			   column<DeletedMessage>(&DeletedMessage::userId),
			   column<DeletedMessage>(&DeletedMessage::dialogId),
			   column<DeletedMessage>(&DeletedMessage::messageId)),
	make_index("idx_deleted_message_userId_dialogId_topicId_messageId",
			   column<DeletedMessage>(&DeletedMessage::userId),
			   column<DeletedMessage>(&DeletedMessage::dialogId),
			   column<DeletedMessage>(&DeletedMessage::topicId),
			   column<DeletedMessage>(&DeletedMessage::messageId)),
	make_index("idx_edited_message_userId_dialogId_messageId",
			   column<EditedMessage>(&EditedMessage::userId),
			   column<EditedMessage>(&EditedMessage::dialogId),
			   column<EditedMessage>(&EditedMessage::messageId)),
	make_table<DeletedMessage>(
		"DeletedMessage",
		make_column("fakeId", &DeletedMessage::fakeId, primary_key().autoincrement()),
		make_column("userId", &DeletedMessage::userId),
		make_column("dialogId", &DeletedMessage::dialogId),
		make_column("groupedId", &DeletedMessage::groupedId),
		make_column("peerId", &DeletedMessage::peerId),
		make_column("fromId", &DeletedMessage::fromId),
		make_column("topicId", &DeletedMessage::topicId),
		make_column("messageId", &DeletedMessage::messageId),
		make_column("date", &DeletedMessage::date),
		make_column("flags", &DeletedMessage::flags),
		make_column("editDate", &DeletedMessage::editDate),
		make_column("views", &DeletedMessage::views),
		make_column("fwdFlags", &DeletedMessage::fwdFlags),
		make_column("fwdFromId", &DeletedMessage::fwdFromId),
		make_column("fwdName", &DeletedMessage::fwdName),
		make_column("fwdDate", &DeletedMessage::fwdDate),
		make_column("fwdPostAuthor", &DeletedMessage::fwdPostAuthor),
		make_column("replyFlags", &DeletedMessage::replyFlags),
		make_column("replyMessageId", &DeletedMessage::replyMessageId),
		make_column("replyPeerId", &DeletedMessage::replyPeerId),
		make_column("replyTopId", &DeletedMessage::replyTopId),
		make_column("replyForumTopic", &DeletedMessage::replyForumTopic),
		make_column("replySerialized", &DeletedMessage::replySerialized),
		make_column("entityCreateDate", &DeletedMessage::entityCreateDate),
		make_column("text", &DeletedMessage::text),
		make_column("textEntities", &DeletedMessage::textEntities),
		make_column("mediaPath", &DeletedMessage::mediaPath),
		make_column("hqThumbPath", &DeletedMessage::hqThumbPath),
		make_column("documentType", &DeletedMessage::documentType),
		make_column("documentSerialized", &DeletedMessage::documentSerialized),
		make_column("thumbsSerialized", &DeletedMessage::thumbsSerialized),
		make_column("documentAttributesSerialized", &DeletedMessage::documentAttributesSerialized),
		make_column("mimeType", &DeletedMessage::mimeType)
	),
	make_table<EditedMessage>(
		"EditedMessage",
		make_column("fakeId", &EditedMessage::fakeId, primary_key().autoincrement()),
		make_column("userId", &EditedMessage::userId),
		make_column("dialogId", &EditedMessage::dialogId),
		make_column("groupedId", &EditedMessage::groupedId),
		make_column("peerId", &EditedMessage::peerId),
		make_column("fromId", &EditedMessage::fromId),
		make_column("topicId", &EditedMessage::topicId),
		make_column("messageId", &EditedMessage::messageId),
		make_column("date", &EditedMessage::date),
		make_column("flags", &EditedMessage::flags),
		make_column("editDate", &EditedMessage::editDate),
		make_column("views", &EditedMessage::views),
		make_column("fwdFlags", &EditedMessage::fwdFlags),
		make_column("fwdFromId", &EditedMessage::fwdFromId),
		make_column("fwdName", &EditedMessage::fwdName),
		make_column("fwdDate", &EditedMessage::fwdDate),
		make_column("fwdPostAuthor", &EditedMessage::fwdPostAuthor),
		make_column("replyFlags", &EditedMessage::replyFlags),
		make_column("replyMessageId", &EditedMessage::replyMessageId),
		make_column("replyPeerId", &EditedMessage::replyPeerId),
		make_column("replyTopId", &EditedMessage::replyTopId),
		make_column("replyForumTopic", &EditedMessage::replyForumTopic),
		make_column("replySerialized", &EditedMessage::replySerialized),
		make_column("entityCreateDate", &EditedMessage::entityCreateDate),
		make_column("text", &EditedMessage::text),
		make_column("textEntities", &EditedMessage::textEntities),
		make_column("mediaPath", &EditedMessage::mediaPath),
		make_column("hqThumbPath", &EditedMessage::hqThumbPath),
		make_column("documentType", &EditedMessage::documentType),
		make_column("documentSerialized", &EditedMessage::documentSerialized),
		make_column("thumbsSerialized", &EditedMessage::thumbsSerialized),
		make_column("documentAttributesSerialized", &EditedMessage::documentAttributesSerialized),
		make_column("mimeType", &EditedMessage::mimeType)
	),
	make_table<DeletedDialog>(
		"DeletedDialog",
		make_column("fakeId", &DeletedDialog::fakeId, primary_key().autoincrement()),
		make_column("userId", &DeletedDialog::userId),
		make_column("dialogId", &DeletedDialog::dialogId),
		make_column("peerId", &DeletedDialog::peerId),
		make_column("folderId", &DeletedDialog::folderId),
		make_column("topMessage", &DeletedDialog::topMessage),
		make_column("lastMessageDate", &DeletedDialog::lastMessageDate),
		make_column("flags", &DeletedDialog::flags),
		make_column("entityCreateDate", &DeletedDialog::entityCreateDate)
	),
	make_table<RegexFilter>(
		"RegexFilter",
		make_column("id", &RegexFilter::id, primary_key()),
		make_column("text", &RegexFilter::text),
		make_column("enabled", &RegexFilter::enabled),
		make_column("reversed", &RegexFilter::reversed),
		make_column("caseInsensitive", &RegexFilter::caseInsensitive),
		make_column("dialogId", &RegexFilter::dialogId)
	),
	make_table<RegexFilterGlobalExclusion>(
		"RegexFilterGlobalExclusion",
		make_column("fakeId", &RegexFilterGlobalExclusion::fakeId, primary_key().autoincrement()),
		make_column("dialogId", &RegexFilterGlobalExclusion::dialogId),
		make_column("filterId", &RegexFilterGlobalExclusion::filterId)
	),
	make_table<SpyMessageRead>(
		"SpyMessageRead",
		make_column("fakeId", &SpyMessageRead::fakeId, primary_key().autoincrement()),
		make_column("userId", &SpyMessageRead::userId),
		make_column("dialogId", &SpyMessageRead::dialogId),
		make_column("messageId", &SpyMessageRead::messageId),
		make_column("entityCreateDate", &SpyMessageRead::entityCreateDate)
	),
	make_table<SpyMessageContentsRead>(
		"SpyMessageContentsRead",
		make_column("fakeId", &SpyMessageContentsRead::fakeId, primary_key().autoincrement()),
		make_column("userId", &SpyMessageContentsRead::userId),
		make_column("dialogId", &SpyMessageContentsRead::dialogId),
		make_column("messageId", &SpyMessageContentsRead::messageId),
		make_column("entityCreateDate", &SpyMessageContentsRead::entityCreateDate)
	)
);

[[nodiscard]] auto &Storage() {
	if (!databaseReady) {
		throw std::runtime_error("Message database unavailable.");
	}
	return database;
}

void SyncSchema() {
	constexpr auto kLatestVersion = 1;
	const auto row = database.table_exists("SchemaVersion")
		? database.get_pointer<SchemaVersion>(1)
		: nullptr;
	const auto version = row ? row->version : 0;
	if (version < 0 || version > kLatestVersion) {
		throw std::runtime_error("Unsupported message database version.");
	}

	// sqlite_orm can drop tables even with preserve=true.
	for (const auto &[table, change] : database.sync_schema_simulate(true)) {
		if (change == sync_schema_result::already_in_sync
			|| change == sync_schema_result::new_table_created
			|| change == sync_schema_result::new_columns_added) {
			continue;
		}
		if (table == "RegexFilter"
			&& change == sync_schema_result::dropped_and_recreated) {
			constexpr auto kLegacyColumns = std::array{
				"id", "text", "enabled", "reversed", "caseInsensitive", "dialogId"
			};
			const auto columns = database.pragma.table_info(table);
			if (std::ranges::equal(
					columns,
					kLegacyColumns,
					{},
					&table_info::name)
				&& !columns.front().pk) {
				continue;
			}
		}
		throw std::runtime_error("Unsafe schema change for " + table);
	}
	database.sync_schema(true);
	if (version < kLatestVersion) {
		database.replace(SchemaVersion{ 1, kLatestVersion });
		const auto saved = database.get_pointer<SchemaVersion>(1);
		if (!saved || saved->version != kLatestVersion) {
			throw std::runtime_error("Cannot record message database version.");
		}
	}
}

void InitializeSchema() {
	database.begin_transaction();
	try {
		SyncSchema();
		database.commit();
	} catch (...) {
		if (!database.get_autocommit()) {
			database.rollback();
		}
		throw;
	}
}

void CopyLegacyDatabase(
		const std::string &legacy,
		const std::string &destination) {
	auto copy = make_storage(destination);
	auto backup = copy.make_backup_from(legacy);
	if (backup.step(-1) != SQLITE_DONE) {
		throw std::runtime_error("Could not migrate the legacy message database.");
	}
}

void PrepareDatabase() {
	const auto legacy = u"./tdata/ayudata.db"_q;
	const auto current = QString::fromStdString(database.filename());
	const auto marker = current + u".migrating"_q;
	const auto sidecars = { u"-wal"_q, u"-shm"_q, u"-journal"_q };
	if (QFile::exists(marker)) {
		if (!QFile::exists(legacy)) {
			throw std::runtime_error("Legacy message database missing during migration recovery.");
		}
		auto interrupted = QTemporaryDir(current + u".interrupted.XXXXXX"_q);
		if (!interrupted.isValid()) {
			throw std::runtime_error("Cannot preserve interrupted database migration.");
		}
		interrupted.setAutoRemove(false);
		const auto saved = interrupted.filePath(u"jeldata.db"_q);
		auto moved = std::vector<QString>();
		for (const auto &suffix : { QString(), u"-wal"_q, u"-shm"_q, u"-journal"_q, u".migrating"_q }) {
			if (!QFile::exists(current + suffix)) {
				continue;
			}
			if (!QFile::rename(current + suffix, saved + suffix)) {
				for (const auto &part : moved) {
					if (!QFile::rename(saved + part, current + part)) {
						LOG(("Cannot restore interrupted migration file from %1").arg(saved + part));
					}
				}
				throw std::runtime_error("Cannot preserve interrupted database migration.");
			}
			moved.push_back(suffix);
		}
	}
	if (QFile::exists(current)) {
		return;
	}
	for (const auto &suffix : sidecars) {
		if (QFile::exists(current + suffix)) {
			throw std::runtime_error("Missing main message database file.");
		}
	}
	if (!QFile::exists(legacy)) {
		return;
	}
	auto staging = QTemporaryDir(current + u".import.XXXXXX"_q);
	if (!staging.isValid()) {
		throw std::runtime_error("Cannot stage legacy message database.");
	}
	const auto path = staging.filePath(u"jeldata.db"_q);
	CopyLegacyDatabase(legacy.toStdString(), path.toStdString());
	for (const auto &suffix : sidecars) {
		if (QFile::exists(path + suffix)) {
			throw std::runtime_error("Incomplete legacy message database snapshot.");
		}
	}
	if (!QFile::rename(path, current)) {
		throw std::runtime_error("Cannot publish legacy message database.");
	}
}

template <typename Message>
[[nodiscard]] auto InArchive(JelArchiveKey key) {
	const auto legacy = (key.dialogId < 0) ? -key.dialogId : key.dialogId;
	return column<Message>(&Message::userId) == key.userId
		&& column<Message>(&Message::dialogId) == key.dialogId
		&& (column<Message>(&Message::peerId) == key.peerId
			|| column<Message>(&Message::peerId) == legacy);
}

[[nodiscard]] auto InTopic(JelArchiveKey key, ID topicId) {
	return InArchive<DeletedMessage>(key)
		&& (column<DeletedMessage>(&DeletedMessage::topicId) == topicId
			|| topicId == 0);
}

} // namespace

void initialize() {
	std::lock_guard lock(databaseMutex);
	if (databaseReady) {
		return;
	}
	try {
		PrepareDatabase();
		InitializeSchema();
		database.open_forever();
		databaseReady = true;
	} catch (const std::exception &ex) {
		LOG(("Message database disabled: %1").arg(ex.what()));
	}
}

void addEditedMessage(const EditedMessage &message) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().insert(message);
	} catch (const std::exception &ex) {
		LOG(("Failed to save edited message: %1").arg(ex.what()));
	}
}

std::vector<EditedMessage> getEditedMessages(
		JelArchiveKey key,
		ID messageId,
		ID minId,
		ID maxId,
		int totalLimit) {
	std::lock_guard lock(databaseMutex);
	try {
		const auto id = column<EditedMessage>(&EditedMessage::fakeId);
		return Storage().get_all<EditedMessage>(
			where(InArchive<EditedMessage>(key)
				&& column<EditedMessage>(&EditedMessage::messageId) == messageId
				&& (id > minId || minId == 0)
				&& (id < maxId || maxId == 0)),
			order_by(id).desc(),
			limit(totalLimit)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to get edited messages: %1").arg(ex.what()));
		return {};
	}
}

bool hasRevisions(JelArchiveKey key, ID messageId) {
	std::lock_guard lock(databaseMutex);
	try {
		return !Storage().select(
			columns(column<EditedMessage>(&EditedMessage::messageId)),
			where(InArchive<EditedMessage>(key)
				&& column<EditedMessage>(&EditedMessage::messageId) == messageId),
			limit(1)
		).empty();
	} catch (std::exception &ex) {
		LOG(("Failed to check if message has revisions: %1").arg(ex.what()));
		return false;
	}
}

void addDeletedMessage(const DeletedMessage &message) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().insert(message);
	} catch (const std::exception &ex) {
		LOG(("Failed to save deleted message: %1").arg(ex.what()));
	}
}

std::vector<DeletedMessage> getDeletedMessages(
		JelArchiveKey key,
		ID topicId,
		ID minId,
		ID maxId,
		int totalLimit,
		const std::string &searchQuery) {
	std::lock_guard lock(databaseMutex);
	try {
		const auto id = column<DeletedMessage>(&DeletedMessage::messageId);
		const auto page = InTopic(key, topicId)
			&& (id > minId || minId == 0)
			&& (id < maxId || maxId == 0);
		if (searchQuery.empty()) {
			return Storage().get_all<DeletedMessage>(
				where(page),
				order_by(id).desc(),
				limit(totalLimit)
			);
		}

		std::string escaped;
		escaped.reserve(searchQuery.size());
		for (const auto c : searchQuery) {
			if (c == '%' || c == '_' || c == '\\') {
				escaped += '\\';
			}
			escaped += c;
		}
		const auto text = column<DeletedMessage>(&DeletedMessage::text);
		return Storage().get_all<DeletedMessage>(
			where(page && like(text, "%" + escaped + "%", "\\")),
			order_by(id).desc(),
			limit(totalLimit)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to get deleted messages: %1").arg(ex.what()));
		return {};
	}
}

bool hasDeletedMessages(JelArchiveKey key, ID topicId) {
	std::lock_guard lock(databaseMutex);
	try {
		return !Storage().select(
			columns(column<DeletedMessage>(&DeletedMessage::dialogId)),
			where(InTopic(key, topicId)),
			limit(1)
		).empty();
	} catch (std::exception &ex) {
		LOG(("Failed to check if dialog has deleted message: %1").arg(ex.what()));
		return false;
	}
}

bool removeDeletedMessage(JelArchiveKey key, ID messageId) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<DeletedMessage>(
			where(InArchive<DeletedMessage>(key)
				&& column<DeletedMessage>(&DeletedMessage::messageId) == messageId));
		return true;
	} catch (const std::exception &ex) {
		LOG(("Failed to remove deleted message: %1").arg(ex.what()));
		return false;
	}
}

bool clearDeletedMessages(JelArchiveKey key, ID topicId) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<DeletedMessage>(where(InTopic(key, topicId)));
		return true;
	} catch (const std::exception &ex) {
		LOG(("Failed to clear deleted messages: %1").arg(ex.what()));
		return false;
	}
}

template<typename T>
std::vector<T> getAllT() {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().get_all<T>();
	} catch (std::exception &ex) {
		LOG(("Failed to get all: %1").arg(ex.what()));
		return {};
	}
}

std::vector<RegexFilter> getAllRegexFilters() {
	return getAllT<RegexFilter>();
}

std::vector<RegexFilterGlobalExclusion> getAllFiltersExclusions() {
	return getAllT<RegexFilterGlobalExclusion>();
}

std::vector<RegexFilter> getExcludedByDialogId(ID dialogId) {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().get_all<RegexFilter>(
			where(in(&RegexFilter::id,
					 Storage().select(columns(&RegexFilterGlobalExclusion::filterId),
									where(is_equal(&RegexFilterGlobalExclusion::dialogId, dialogId))
					 )
			))
		);
	} catch (std::exception &ex) {
		LOG(("Failed to get excluded by dialog id: %1").arg(ex.what()));
		return {};
	}
}

int getCount() {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().count<RegexFilter>();
	} catch (std::exception &ex) {
		LOG(("Failed to get count: %1").arg(ex.what()));
		return 0;
	}
}

RegexFilter getById(std::vector<char> id) {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().get<RegexFilter>(id);
	} catch (std::exception &ex) {
		LOG(("Failed to get filters by id: %1").arg(ex.what()));
		return {};
	}
}

std::vector<RegexFilter> getShared() {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().get_all<RegexFilter>(
			where(is_null(column<RegexFilter>(&RegexFilter::dialogId)))
		);
	} catch (std::exception &ex) {
		LOG(("Failed to get shared filters: %1").arg(ex.what()));
		return {};
	}
}

std::vector<RegexFilter> getByDialogId(ID dialogId) {
	std::lock_guard lock(databaseMutex);
	try {
		return Storage().get_all<RegexFilter>(
			where(column<RegexFilter>(&RegexFilter::dialogId) == dialogId)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to get filters by dialog id: %1").arg(ex.what()));
		return {};
	}
}

void addRegexFilter(const RegexFilter &filter) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().replace(filter);
	} catch (const std::exception &ex) {
		LOG(("Failed to save regex filter: %1").arg(ex.what()));
	}
}

void addRegexExclusion(const RegexFilterGlobalExclusion &exclusion) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().insert(exclusion);
	} catch (const std::exception &ex) {
		LOG(("Failed to save regex filter exclusion: %1").arg(ex.what()));
	}
}

void updateRegexFilter(const RegexFilter &filter) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().update_all(
			set(
				c(&RegexFilter::text) = filter.text,
				c(&RegexFilter::enabled) = filter.enabled,
				c(&RegexFilter::reversed) = filter.reversed,
				c(&RegexFilter::caseInsensitive) = filter.caseInsensitive,
				c(&RegexFilter::dialogId) = filter.dialogId
			),
			where(c(&RegexFilter::id) == filter.id)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to update regex filter for some reason: %1").arg(ex.what()));
	}
}

void deleteFilter(const std::vector<char> &id) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<RegexFilter>(
			where(column<RegexFilter>(&RegexFilter::id) == id)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to delete regex filter for some reason: %1").arg(ex.what()));
	}
}

void deleteExclusionsByFilterId(const std::vector<char> &id) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<RegexFilterGlobalExclusion>(
			where(column<RegexFilterGlobalExclusion>(&RegexFilterGlobalExclusion::filterId) == id)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to delete regex filter exclusion by filter id for some reason: %1").arg(ex.what()));
	}
}

void deleteExclusion(ID dialogId, std::vector<char> filterId) {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<RegexFilterGlobalExclusion>(
			where(column<RegexFilterGlobalExclusion>(&RegexFilterGlobalExclusion::filterId) == filterId and
				column<RegexFilterGlobalExclusion>(&RegexFilterGlobalExclusion::dialogId) == dialogId
			)
		);
	} catch (std::exception &ex) {
		LOG(("Failed to delete regex filter exclusion for some reason: %1").arg(ex.what()));
	}
}

void deleteAllFilters() {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<RegexFilter>();
	} catch (std::exception &ex) {
		LOG(("Failed to delete all regex filter for some reason: %1").arg(ex.what()));
	}
}

void deleteAllExclusions() {
	std::lock_guard lock(databaseMutex);
	try {
		Storage().remove_all<RegexFilterGlobalExclusion>();
	} catch (std::exception &ex) {
		LOG(("Failed to delete all regex filter exclusions for some reason: %1").arg(ex.what()));
	}
}

bool hasFilters() {
	std::lock_guard lock(databaseMutex);
	try {
		return !Storage().select(
			columns(column<RegexFilter>(&RegexFilter::id)),
			limit(1)
		).empty();
	} catch (std::exception &ex) {
		LOG(("Failed to check if there's any filters: %1").arg(ex.what()));
		return false;
	}
}

bool hasPerDialogFilters() {
	std::lock_guard lock(databaseMutex);
	try {
		return
			!Storage().select(
				columns(column<RegexFilter>(&RegexFilter::id)),
				where(is_not_null(column<RegexFilter>(&RegexFilter::dialogId))),
				limit(1)
			).empty() ||
			!Storage().select(
				columns(column<RegexFilterGlobalExclusion>(&RegexFilterGlobalExclusion::fakeId)),
				limit(1)
			).empty();
	} catch (std::exception &ex) {
		LOG(("Failed to check if there's any filters: %1").arg(ex.what()));
		return false;
	}
}

}
