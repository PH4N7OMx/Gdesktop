// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include "api/api_common.h"

class HistoryItem;
namespace Dialogs {
class MainList;
} // namespace Dialogs
namespace Main {
class Session;
} // namespace Main

enum class JelReadTarget { Local, Server };
void MarkAsReadChatList(not_null<Dialogs::MainList*> list, JelReadTarget target);

void markReadAfterAction(not_null<History*> history);
void readHistory(not_null<HistoryItem*> message);

int getScheduleTime(int64 sumSize);

void applyGhostScheduling(
	not_null<Main::Session*> session,
	Api::SendOptions &options,
	int delaySeconds = 12);

void applyGhostScheduling(
	Api::SendAction &action,
	const QString &text = QString(),
	int delaySeconds = 12);
