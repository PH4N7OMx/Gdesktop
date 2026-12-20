// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"

class HistoryItem;

bool isMessageHidden(not_null<HistoryItem*> item);

bool isMessageSavable(not_null<const HistoryItem *> item);
void processMessageDelete(not_null<HistoryItem *> item);
