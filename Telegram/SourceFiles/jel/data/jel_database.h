// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "jel/data/entities.h"

namespace JelDatabase {

void initialize();

void addEditedMessage(const EditedMessage &message);
[[nodiscard]] std::vector<EditedMessage> getEditedMessages(
	JelArchiveKey key,
	ID messageId,
	ID minId,
	ID maxId,
	int totalLimit);
[[nodiscard]] bool hasRevisions(JelArchiveKey key, ID messageId);

void addDeletedMessage(const DeletedMessage &message);
[[nodiscard]] std::vector<DeletedMessage> getDeletedMessages(
	JelArchiveKey key,
	ID topicId,
	ID minId,
	ID maxId,
	int totalLimit,
	const std::string &searchQuery = {});
[[nodiscard]] bool hasDeletedMessages(JelArchiveKey key, ID topicId);
[[nodiscard]] bool removeDeletedMessage(JelArchiveKey key, ID messageId);
[[nodiscard]] bool clearDeletedMessages(JelArchiveKey key, ID topicId);

std::vector<RegexFilter> getAllRegexFilters();
RegexFilter getById(std::vector<char> id);
std::vector<RegexFilter> getShared();
std::vector<RegexFilter> getByDialogId(ID dialogId);
std::vector<RegexFilterGlobalExclusion> getAllFiltersExclusions();
std::vector<RegexFilter> getExcludedByDialogId(ID dialogId);

int getCount();

void addRegexFilter(const RegexFilter &filter);
void addRegexExclusion(const RegexFilterGlobalExclusion &exclusion);

void updateRegexFilter(const RegexFilter &filter);

void deleteFilter(const std::vector<char> &id);
void deleteExclusionsByFilterId(const std::vector<char> &id);
void deleteExclusion(ID dialogId, std::vector<char> filterId);

void deleteAllFilters();
void deleteAllExclusions();

bool hasFilters();
bool hasPerDialogFilters();

} // namespace JelDatabase
