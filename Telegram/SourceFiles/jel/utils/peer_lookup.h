// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include "jel/data/entities.h"
#include <QtCore/QString>

class PeerData;
namespace Main {
class Session;
} // namespace Main
namespace Data {
class Session;
} // namespace Data

using UsernameResolverCallback = Fn<void(const QString &, PeerData *)>;

Main::Session *getSession(ID userId);

ID getDialogIdFromPeer(not_null<PeerData*> peer);

ID getBareID(not_null<PeerData*> peer);

void searchUserById(ID userId, Main::Session *session, const UsernameResolverCallback &callback);
void searchChatById(ID chatId, Main::Session *session, const UsernameResolverCallback &callback);

ID getUserIdFromPackId(uint64 id);

[[nodiscard]] PeerData *LoadedPeerFromDialogId(
	not_null<Data::Session*> data,
	ID dialogId);
