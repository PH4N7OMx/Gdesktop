#include "core/update_github.h"

#include "core/update_windows_files.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QVersionNumber>
#include <QtCore/QtEndian>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#ifdef GUMMYGRAM_GITHUB_UPDATES
#include <windows.h>
#include <winver.h>
#endif

#include <memory>
#include <string>

namespace Core::Updates {
namespace {

constexpr auto kReadBuffer = 512 * 1024;
constexpr auto kReleases = "https://github.com/PH4N7OMx/Gdesktop/releases/";
constexpr auto kIndex = "gummygram-stable-v1.json";

[[nodiscard]] bool ValidTag(const QString &tag) {
	static const auto Pattern = QRegularExpression(QStringLiteral(
		"\\Av[1-9][0-9]{0,2}(?:\\.(?:0|[1-9][0-9]{0,2})){2}\\.[1-9][0-9]{0,4}\\z"));
	return Pattern.match(tag).hasMatch() && tag.section('.', -1).toInt() <= 65535;
}

#ifdef GUMMYGRAM_GITHUB_UPDATES
[[nodiscard]] bool WindowsX64Binary(const QString &path) {
	const auto native = QDir::toNativeSeparators(path).toStdWString();
	const auto flags = GetFileAttributesW(native.c_str());
	auto file = QFile(path);
	if (flags == INVALID_FILE_ATTRIBUTES
		|| (flags & FILE_ATTRIBUTE_REPARSE_POINT)
		|| !file.open(QIODevice::ReadOnly)) {
		return false;
	}
	const auto header = file.read(64);
	return header.size() == 64
		&& header.startsWith("MZ")
		&& file.seek(qFromLittleEndian<quint32>(header.constData() + 0x3c))
		&& file.read(6) == QByteArray("PE\0\0\x64\x86", 6);
}

[[nodiscard]] bool CheckBinaryVersion(
		const QString &path,
		const QString &description,
		const GithubRelease &release) {
	const auto native = QDir::toNativeSeparators(path).toStdWString();
	const auto size = GetFileVersionInfoSizeW(native.c_str(), nullptr);
	if (!size || size > 1024 * 1024) {
		return false;
	}
	auto data = QByteArray(size, Qt::Uninitialized);
	if (!GetFileVersionInfoW(native.c_str(), 0, size, data.data())) {
		return false;
	}
	const auto field = [&](const wchar_t *key) {
		const auto name = std::wstring(L"\\StringFileInfo\\040904b0\\") + key;
		auto text = LPVOID(nullptr);
		auto length = UINT(0);
		return (VerQueryValueW(data.constData(), name.c_str(), &text, &length)
			&& length > 1)
			? QString::fromWCharArray(static_cast<const wchar_t*>(text), length - 1)
			: QString();
	};
	return field(L"FileDescription") == description
		&& field(L"ProductVersion") == release.tag.mid(1)
		&& field(L"GummyBuild") == QString::number(release.build);
}
#endif // GUMMYGRAM_GITHUB_UPDATES

[[nodiscard]] bool AllowedRedirect(const QUrl &url, const QUrl &original) {
	if (!url.isValid()
		|| url.scheme() != "https"
		|| url.port(443) != 443
		|| !url.userInfo().isEmpty()
		|| url.hasFragment()) {
		return false;
	}
	const auto host = url.host();
	if (host == "github.com") {
		const auto prefix = QStringLiteral("/PH4N7OMx/Gdesktop/releases/download/");
		const auto tag = url.path().section('/', -2, -2);
		return original.fileName() == QLatin1String(kIndex)
			&& ValidTag(tag)
			&& url.path() == prefix + tag + '/' + original.fileName();
	}
	return (host == "release-assets.githubusercontent.com"
			|| host == "objects.githubusercontent.com")
		&& url.path().startsWith(QStringLiteral("/github-production-release-asset/"));
}

[[nodiscard]] QNetworkReply *Request(
		QNetworkAccessManager &network,
		const QUrl &url,
		qint64 offset = 0) {
	auto request = QNetworkRequest(url);
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::UserVerifiedRedirectPolicy);
	request.setMaximumRedirectsAllowed(4);
	request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
	request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
	request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
	request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
	request.setRawHeader("Accept-Encoding", "identity");
	if (offset) {
		request.setRawHeader("Range", "bytes=" + QByteArray::number(offset) + '-');
	}
	const auto reply = network.get(request);
	QObject::connect(reply, &QNetworkReply::redirected, reply, [=](const QUrl &next) {
		if (AllowedRedirect(reply->url().resolved(next), url)) {
			reply->redirectAllowed();
		} else {
			reply->abort();
		}
	});
	return reply;
}

[[nodiscard]] int Status(QNetworkReply *reply) {
	return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

struct Download {
	QFile file;
	qint64 offset = 0;
	bool headersChecked = false;
	bool failed = false;
};

[[nodiscard]] bool CheckHeaders(
		QNetworkReply *reply,
		Download &download,
		qint64 size) {
	if (Status(reply) == 200) {
		if (download.offset && (!download.file.resize(0) || !download.file.seek(0))) {
			return false;
		}
		download.offset = 0;
	} else if (Status(reply) == 206 && download.offset) {
		const auto range = "bytes " + QByteArray::number(download.offset)
			+ '-' + QByteArray::number(size - 1) + '/' + QByteArray::number(size);
		if (reply->rawHeader("Content-Range") != range) {
			return false;
		}
	} else {
		return false;
	}
	const auto length = reply->rawHeader("Content-Length");
	return length.isEmpty() || length == QByteArray::number(size - download.offset);
}

} // namespace

QString GithubRelease::filename() const {
	return QStringLiteral("td-update-win-x64-%1").arg(build);
}

QUrl GithubRelease::downloadUrl() const {
	return QUrl(QLatin1String(kReleases) + QStringLiteral("download/")
		+ tag + '/' + filename());
}

QByteArray GithubRelease::index() const {
	const auto target = QJsonObject{
		{ "build", qint64(build) },
		{ "size", size },
		{ "sha256", QString::fromLatin1(sha256) },
	};
	return QJsonDocument(QJsonObject{
		{ "schema", 1 },
		{ "product", "GummyGram" },
		{ "channel", "stable" },
		{ "tag", tag },
		{ "targets", QJsonObject{ { "win64", target } } },
	}).toJson(QJsonDocument::Compact);
}

bool GithubRelease::newerThan(quint32 current, const QString &version) const {
	return build > current
		&& QVersionNumber::fromString(tag.mid(1)) > QVersionNumber::fromString(version);
}

QString GithubReleaseLink(const QString &tag) {
	return QLatin1String(kReleases) + (tag.isEmpty()
		? QStringLiteral("latest")
		: QStringLiteral("tag/") + tag);
}

std::optional<GithubRelease> ParseGithubRelease(const QByteArray &data) {
	if (data.isEmpty() || data.size() > kGithubIndexLimit) {
		return std::nullopt;
	}
	const auto index = QJsonDocument::fromJson(data).object();
	const auto tag = index.value("tag").toString();
	const auto target = index.value("targets").toObject().value("win64").toObject();
	const auto build = target.value("build").toInteger();
	const auto size = target.value("size").toInteger();
	const auto digest = target.value("sha256").toString().toLatin1();
	if (index.value("schema").toInteger() != 1
		|| index.value("product").toString() != "GummyGram"
		|| index.value("channel").toString() != "stable"
		|| !ValidTag(tag)
		|| build < 1017 || build > 999999999
		|| size <= 0 || size > kMaxPayloadSize
		|| digest.size() != 64
		|| QByteArray::fromHex(digest).toHex() != digest) {
		return std::nullopt;
	}
	const auto result = GithubRelease{ tag, quint32(build), size, digest };
	return (result.index() == data.trimmed())
		? std::make_optional(result)
		: std::nullopt;
}

bool MatchesGithubRelease(
		const GithubRelease &release,
		const VerifiedUpdate &verified,
		qint64 now) {
	const auto &envelope = verified.envelope;
	const auto expires = verified.manifest.expires;
	return (!expires || expires > now)
		&& envelope.channel == Channel::Stable
		&& envelope.target == Target{ Os::Windows, Arch::X64 }
		&& envelope.version == MakeUpdateVersion(release.build, 0)
		&& envelope.package.size() == release.size
		&& QCryptographicHash::hash(
			envelope.package,
			QCryptographicHash::Sha256).toHex() == release.sha256;
}

bool ValidGithubDistribution(
		const QString &directory,
		[[maybe_unused]] const GithubRelease &release) {
	auto expected = QSet<QString>{ QStringLiteral("Updater.exe") };
	for (const auto name : kPortableFiles) {
		expected.insert(QString::fromWCharArray(name));
	}
	auto pending = QStringList{ QString() };
	while (!pending.isEmpty()) {
		const auto prefix = pending.takeLast();
		const auto dir = QDir(QDir(directory).filePath(prefix));
		const auto info = QFileInfo(dir.absolutePath());
		if (!info.isDir() || info.isSymLink() || info.isJunction()) {
			return false;
		}
		const auto entries = dir.entryInfoList(
			QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
		for (const auto &entry : entries) {
			const auto path = prefix + entry.fileName();
			if (entry.isSymLink() || entry.isJunction()) {
				return false;
			} else if (entry.isDir()) {
				pending.push_back(path + '/');
			} else if (!entry.isFile() || entry.size() <= 0 || !expected.remove(path)) {
				return false;
			}
#ifdef GUMMYGRAM_GITHUB_UPDATES
			if (entry.isFile() && !WindowsX64Binary(entry.absoluteFilePath())) {
				return false;
			}
#endif // GUMMYGRAM_GITHUB_UPDATES
		}
	}
	if (!expected.isEmpty()) {
		return false;
	}
#ifdef GUMMYGRAM_GITHUB_UPDATES
	const auto dir = QDir(directory);
	return CheckBinaryVersion(
		dir.filePath(QStringLiteral("GummyGram.exe")),
		QStringLiteral("GummyGram Desktop"),
		release) && CheckBinaryVersion(
		dir.filePath(QStringLiteral("Updater.exe")),
		QStringLiteral("GummyGram Desktop Updater"),
		release);
#else
	return false;
#endif // GUMMYGRAM_GITHUB_UPDATES
}

void CheckGithubRelease(
		QNetworkAccessManager &network,
		GithubCheckDone done) {
	const auto url = QUrl(QLatin1String(kReleases)
		+ QStringLiteral("latest/download/") + QLatin1String(kIndex));
	const auto reply = Request(network, url);
	reply->setReadBufferSize(kGithubIndexLimit + 1);
	const auto redirectedTag = std::make_shared<QString>();
	QObject::connect(reply, &QNetworkReply::redirected, &network, [=](const QUrl &next) {
		if (reply->url().resolved(next).host() == "github.com") {
			*redirectedTag = next.path().section('/', -2, -2);
		}
	});
	QObject::connect(reply, &QNetworkReply::readyRead, &network, [=] {
		if (reply->bytesAvailable() > kGithubIndexLimit) {
			reply->abort();
		}
	});
	QObject::connect(reply, &QNetworkReply::finished, &network, [=] {
		reply->deleteLater();
		auto release = (reply->error() == QNetworkReply::NoError && Status(reply) == 200)
			? ParseGithubRelease(reply->read(kGithubIndexLimit + 1))
			: std::nullopt;
		if (release && !redirectedTag->isEmpty() && release->tag != *redirectedTag) {
			release.reset();
		}
		done(std::move(release));
	});
}

void DownloadGithubRelease(
		QNetworkAccessManager &network,
		const GithubRelease &release,
		const QString &directory,
		GithubProgress progress,
		GithubDownloadDone done) {
	auto dir = QDir(directory);
	const auto name = QStringLiteral("package-%1.part").arg(QString::fromLatin1(release.sha256));
	const auto path = dir.absoluteFilePath(name);
	const auto download = std::make_shared<Download>();
	auto &file = download->file;
	file.setFileName(path);
	const auto info = QFileInfo(path);
	if (!dir.mkpath(QStringLiteral("."))
		|| QFileInfo(directory).isSymLink()
		|| QFileInfo(directory).isJunction()
		|| info.isSymLink()
		|| (info.exists() && !info.isFile())
		|| !file.open(QIODevice::ReadWrite)) {
		done({});
		return;
	}
	for (const auto &stale : dir.entryList({ "package-*.part" }, QDir::Files)) {
		if (stale != name) {
			dir.remove(stale);
		}
	}
	download->offset = file.size();
	if (download->offset == release.size) {
		file.close();
		done(path);
		return;
	} else if (download->offset > release.size || !file.seek(download->offset)) {
		file.remove();
		done({});
		return;
	}
	const auto reply = Request(network, release.downloadUrl(), download->offset);
	reply->setReadBufferSize(kReadBuffer);
	const auto read = [=] {
		if (download->failed || !reply->bytesAvailable()) {
			return;
		}
		if (Status(reply) >= 300) {
			reply->read(kReadBuffer);
			return;
		}
		if (!download->headersChecked && !CheckHeaders(reply, *download, release.size)) {
			download->failed = true;
			reply->abort();
			return;
		}
		download->headersChecked = true;
		auto &output = download->file;
		while (reply->bytesAvailable()) {
			const auto chunk = reply->read(kReadBuffer);
			if (chunk.isEmpty()
				|| output.pos() + chunk.size() > release.size
				|| output.write(chunk) != chunk.size()) {
				download->failed = true;
				reply->abort();
				return;
			}
		}
		progress(output.pos(), release.size);
	};
	QObject::connect(reply, &QNetworkReply::readyRead, &network, read);
	QObject::connect(reply, &QNetworkReply::finished, &network, [=] {
		reply->deleteLater();
		if (reply->error() == QNetworkReply::NoError) {
			read();
		}
		auto &output = download->file;
		const auto complete = !download->failed
			&& reply->error() == QNetworkReply::NoError
			&& download->headersChecked
			&& output.pos() == release.size
			&& output.flush();
		output.close();
		if (download->failed || Status(reply) == 416) {
			output.remove();
		}
		done(complete ? path : QString());
	});
}

} // namespace Core::Updates
