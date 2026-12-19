// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

class History;
class HistoryItem;
struct HistoryItemCommonFields;
class JelMessageBase;

namespace JelMapper {

void storeContent(not_null<HistoryItem*> item, JelMessageBase &message);
[[nodiscard]] not_null<HistoryItem*> restoreContent(
	not_null<History*> history,
	HistoryItemCommonFields fields,
	const JelMessageBase &message);
int mapItemFlagsToMTPFlags(not_null<HistoryItem*> item);

} // namespace JelMapper
