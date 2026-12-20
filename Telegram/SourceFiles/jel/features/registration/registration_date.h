// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include "ui/text/text_entity.h"

class PeerData;

void getRegistrationDate(not_null<PeerData*> peer, Fn<void(TextWithEntities)> callback, PeerData *contextPeer = nullptr);
