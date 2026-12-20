// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include "rpl/lifetime.h"
#include "rpl/variable.h"

class MessageShotSettings {
public:
	[[nodiscard]] bool showBackground() const { return _showBackground.current(); }
	[[nodiscard]] bool showDate() const { return _showDate.current(); }
	[[nodiscard]] bool showReactions() const { return _showReactions.current(); }
	[[nodiscard]] bool showHeaderDecorations() const { return _showHeaderDecorations.current(); }
	[[nodiscard]] bool showColorfulReplies() const { return _showColorfulReplies.current(); }
	[[nodiscard]] bool revealSpoilers() const { return _revealSpoilers.current(); }
	[[nodiscard]] int embeddedThemeType() const { return _embeddedThemeType.current(); }
	[[nodiscard]] uint32 embeddedThemeAccentColor() const { return _embeddedThemeAccentColor.current(); }
	[[nodiscard]] uint64 cloudThemeId() const { return _cloudThemeId.current(); }
	[[nodiscard]] uint64 cloudThemeAccessHash() const { return _cloudThemeAccessHash.current(); }
	[[nodiscard]] uint64 cloudThemeDocumentId() const { return _cloudThemeDocumentId.current(); }
	[[nodiscard]] const QString &cloudThemeTitle() const { return _cloudThemeTitle.current(); }
	[[nodiscard]] uint64 cloudThemeAccountId() const { return _cloudThemeAccountId.current(); }

	void setShowBackground(bool val);
	void setShowDate(bool val);
	void setShowReactions(bool val);
	void setShowHeaderDecorations(bool val);
	void setShowColorfulReplies(bool val);
	void setRevealSpoilers(bool val);

	void setEmbeddedTheme(int type, uint32 accentColor = 0);
	void setCloudTheme(uint64 accountId, uint64 id, uint64 accessHash, uint64 documentId, const QString &title);
	void clearTheme();

	friend struct JelSettingsJson;

private:
	friend class JelSettings;
	[[nodiscard]] bool isCloudThemeEmpty() const;
	void clearCloudThemeData();

	rpl::variable<bool> _showBackground = true;
	rpl::variable<bool> _showDate = true;
	rpl::variable<bool> _showReactions = true;
	rpl::variable<bool> _showHeaderDecorations = true;
	rpl::variable<bool> _showColorfulReplies = true;
	rpl::variable<bool> _revealSpoilers = false;

	rpl::variable<int> _embeddedThemeType = -1;
	rpl::variable<uint32> _embeddedThemeAccentColor = 0;

	rpl::variable<uint64> _cloudThemeId = 0;
	rpl::variable<uint64> _cloudThemeAccessHash = 0;
	rpl::variable<uint64> _cloudThemeDocumentId = 0;
	rpl::variable<QString> _cloudThemeTitle;
	rpl::variable<uint64> _cloudThemeAccountId = 0;

};
