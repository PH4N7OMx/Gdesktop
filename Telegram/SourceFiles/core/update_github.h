#pragma once

#include "core/update_verify.h"

#include <QtCore/QUrl>

#include <functional>

class QNetworkAccessManager;

namespace Core::Updates {

inline constexpr auto kGithubIndexLimit = 16 * 1024;

struct GithubRelease {
	QString tag;
	quint32 build = 0;
	qint64 size = 0;
	QByteArray sha256;

	[[nodiscard]] QString filename() const;
	[[nodiscard]] QUrl downloadUrl() const;
	[[nodiscard]] QByteArray index() const;
	[[nodiscard]] bool newerThan(quint32 current, const QString &version) const;
};

[[nodiscard]] QString GithubReleaseLink(const QString &tag = {});
[[nodiscard]] std::optional<GithubRelease> ParseGithubRelease(
	const QByteArray &data);
[[nodiscard]] bool MatchesGithubRelease(
	const GithubRelease &release,
	const VerifiedUpdate &verified,
	qint64 now);
[[nodiscard]] bool ValidGithubDistribution(
	const QString &directory,
	const GithubRelease &release);

using GithubCheckDone = std::function<void(std::optional<GithubRelease>)>;
using GithubProgress = std::function<void(qint64, qint64)>;
using GithubDownloadDone = std::function<void(QString)>;

void CheckGithubRelease(
	QNetworkAccessManager &network,
	GithubCheckDone done);
void DownloadGithubRelease(
	QNetworkAccessManager &network,
	const GithubRelease &release,
	const QString &directory,
	GithubProgress progress,
	GithubDownloadDone done);

} // namespace Core::Updates
