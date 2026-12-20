#include "core/update_channel.h"
#include "core/update_github.h"
#include "core/update_keys.h"
#include "core/update_unpack.h"
#include "core/update_windows_files.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#include <algorithm>
#include <cstring>
#include <iostream>
#include <memory>

namespace {

using namespace Core::Updates;

constexpr auto kTarget = Target{ Os::Windows, Arch::X64 };
auto Checks = 0;
auto Failures = 0;

void Check(bool condition, const char *name) {
	++Checks;
	if (!condition) {
		++Failures;
		std::cerr << "FAILED: " << name << std::endl;
	}
}

[[nodiscard]] QByteArray Read(const QString &path, qint64 limit) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly) || file.size() > limit) {
		return {};
	}
	return file.read(limit);
}

[[nodiscard]] QByteArray Digest(const QString &path) {
	auto file = QFile(path);
	auto hash = QCryptographicHash(QCryptographicHash::Sha256);
	return (file.open(QIODevice::ReadOnly) && hash.addData(&file))
		? hash.result()
		: QByteArray();
}

[[nodiscard]] bool VerifyPackage(
		const QString &index,
		const QString &directory,
		const QString &previous) {
	const auto release = ParseGithubRelease(Read(index, kGithubIndexLimit));
	const auto tag = 'v' + QString::fromLatin1(Core::ClientVersionStr);
	if (!release
		|| release->tag != tag
		|| release->build != Core::UpdateBuild
		|| !ValidGithubDistribution(directory, *release)) {
		std::cerr << "Release index or Windows binary versions disagree with the build.\n";
		return false;
	}
	const auto package = Read(
		QFileInfo(index).dir().filePath(release->filename()),
		kMaxPayloadSize);
	const auto embedded = ParseVerifiedManifest(
		EmbeddedManifest(),
		EmbeddedManifestSignature(),
		RootPublicKeyPem());
	const auto now = QDateTime::currentSecsSinceEpoch();
	const auto verify = [&](const std::optional<Manifest> &held, quint64 running) {
		return VerifyUpdate(
			package,
			Channel::Stable,
			false,
			kTarget,
			running,
			held,
			RootPublicKeyPem(),
			now);
	};
	const auto before = MakeUpdateVersion(Core::UpdateBuild - 1, 0);
	const auto verified = verify(embedded, before);
	if (!embedded
		|| !verified
		|| verified->envelope.manifest != EmbeddedManifest()
		|| !MatchesGithubRelease(*release, *verified, now)
		|| verify(embedded, Core::RunningUpdateVersion())) {
		std::cerr << "Package verification or replay check failed.\n";
		return false;
	}
	if (!previous.isEmpty()) {
		const auto dir = QDir(previous);
		const auto root = Read(dir.filePath("root-public.pem"), 1024);
		const auto held = ParseVerifiedManifest(
			Read(dir.filePath("manifest.min.json"), 256 * 1024),
			Read(dir.filePath("manifest.sig"), 64),
			root);
		if (root != RootPublicKeyPem() || !held || !verify(held, before)) {
			std::cerr << "The previous release would not accept this package.\n";
			return false;
		}
	}
	const auto data = DecompressUpdatePayload(*verified);
	auto extracted = QTemporaryDir();
	if (!data
		|| !extracted.isValid()
		|| !ExtractUpdateFiles(*data, verified->envelope.version, extracted.path())
		|| !ValidGithubDistribution(extracted.path(), *release)) {
		std::cerr << "Signed payload could not be staged by the client.\n";
		return false;
	}
	auto files = QStringList{ QStringLiteral("Updater.exe") };
	for (const auto name : kPortableFiles) {
		files.push_back(QString::fromWCharArray(name));
	}
	for (const auto &name : files) {
		const auto expected = Digest(QDir(directory).filePath(name));
		if (expected.isEmpty() || expected != Digest(extracted.filePath(name))) {
			std::cerr << "Different portable file: " << name.toStdString() << '\n';
			return false;
		}
	}
	std::cout << "Verified " << tag.toStdString() << ", build " << release->build
		<< ": signatures, target, index, replay and all portable files.\n";
	return true;
}

class Reply final : public QNetworkReply {
public:
	Reply(QObject *parent, const QNetworkRequest &request)
	: QNetworkReply(parent) {
		setRequest(request);
		setUrl(request.url());
		open(QIODevice::ReadOnly | QIODevice::Unbuffered);
	}

	void abort() override {
		if (!isFinished()) {
			setError(OperationCanceledError, "Cancelled");
			setFinished(true);
			finished();
		}
	}

	void respond(
			int status,
			const QByteArray &bytes,
			const QByteArray &range = {},
			const QByteArray &length = {}) {
		setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
		if (!range.isEmpty()) {
			setRawHeader("Content-Range", range);
		}
		if (!length.isEmpty()) {
			setRawHeader("Content-Length", length);
		}
		_data = bytes;
		readyRead();
		if (!isFinished()) {
			setFinished(true);
			finished();
		}
	}

	qint64 bytesAvailable() const override {
		return _data.size();
	}

private:
	qint64 readData(char *buffer, qint64 length) override {
		const auto count = std::min<qint64>(length, _data.size());
		if (!count) {
			return -1;
		}
		std::memcpy(buffer, _data.constData(), count);
		_data.remove(0, count);
		return count;
	}

	QByteArray _data;

};

class Network final : public QNetworkAccessManager {
public:
	Reply *last = nullptr;

private:
	QNetworkReply *createRequest(
			Operation operation,
			const QNetworkRequest &request,
			QIODevice *body) override {
		Check(operation == GetOperation && !body, "GET without a request body");
		last = new Reply(this, request);
		return last;
	}

};

[[nodiscard]] GithubRelease Example() {
	return { "v7.5.3.2", 10002, 6, QByteArray(64, 'a') };
}

void TestIndex() {
	const auto release = Example();
	const auto index = release.index();
	const auto parsed = ParseGithubRelease(index);
	Check(parsed && parsed->index() == index, "index round trip");
	Check(release.newerThan(10001, "7.5.3.1"), "fork revision without a rebase");
	Check(release.newerThan(9998, "7.5.2.9"), "skipping releases");
	Check(!release.newerThan(10002, "7.5.3.1"), "reused build");
	Check(!release.newerThan(10001, "7.5.3.10"), "numeric revision comparison");
	Check(!release.newerThan(10003, "7.5.2.1"), "old build");
	Check(!release.newerThan(10001, "7.6.0.1"), "old base");
	Check(release.downloadUrl().toString()
		== "https://github.com/PH4N7OMx/Gdesktop/releases/download/v7.5.3.2/td-update-win-x64-10002",
		"fixed repository and pinned asset");
	Check(GithubReleaseLink(release.tag)
		== "https://github.com/PH4N7OMx/Gdesktop/releases/tag/v7.5.3.2",
		"matching release notes");
	const auto reject = [&](QByteArray from, QByteArray to) {
		Check(!ParseGithubRelease(QByteArray(index).replace(from, to)), to.constData());
	};
	reject("GummyGram", "Telegram");
	reject("stable", "canary-public");
	reject("win64", "winarm");
	reject("v7.5.3.2", "v7.5.3.2/other");
	reject("v7.5.3.2", "v7.5.3.0");
	reject("v7.5.3.2", "v7.5.3.65536");
	reject("10002", "-1");
	reject("10002", "10002.25");
	reject("10002", "1000000000");
	reject("10002", "\"10002\"");
	reject("\"size\":6", "\"size\":268435457");
	reject("\"size\":6", "\"size\":0");
	reject("aaaa", "zzzz");
	reject("\"schema\":1", "\"schema\":2");
	reject("\"schema\":1", "\"schema\":2,\"schema\":1");
	reject("\"win64\":", "\"win64\":{},\"win64\":");
	reject("\"build\":", "\"url\":\"https://example.org/other\",\"build\":");
	Check(!ParseGithubRelease("{"), "malformed JSON");
	Check(!ParseGithubRelease(index + QByteArray(kGithubIndexLimit, ' ')), "overlong index");
}

void TestDiscovery() {
	auto network = Network();
	auto result = std::optional<GithubRelease>();
	auto calls = 0;
	const auto check = [&] {
		CheckGithubRelease(network, [&](auto value) {
			result = std::move(value);
			++calls;
		});
	};
	check();
	const auto reply = network.last;
	Check(reply->url().toString()
		== "https://github.com/PH4N7OMx/Gdesktop/releases/latest/download/gummygram-stable-v1.json",
		"stable discovery URL");
	auto allowed = 0;
	QObject::connect(reply, &QNetworkReply::redirectAllowed, [&] { ++allowed; });
	reply->redirected(QUrl("/PH4N7OMx/Gdesktop/releases/download/v7.5.3.2/gummygram-stable-v1.json"));
	reply->redirected(QUrl("https://release-assets.githubusercontent.com/github-production-release-asset/1/2"));
	Check(allowed == 2, "GitHub tag and CDN redirects");
	reply->respond(200, Example().index());
	Check(result && calls == 1, "resolved release");
	check();
	network.last->respond(404, Example().index());
	Check(!result && calls == 2, "missing release is not a successful check");
	check();
	network.last->respond(200, QByteArray(kGithubIndexLimit + 1, 'a'));
	Check(!result && calls == 3, "oversized response aborted once");
	check();
	network.last->redirected(QUrl("/PH4N7OMx/Gdesktop/releases/download/v7.5.3.3/gummygram-stable-v1.json"));
	network.last->respond(200, Example().index());
	Check(!result && calls == 4, "index must identify the redirected release");
	for (const auto url : {
			"https://github.com/another/repo/releases/download/v7.5.3.2/gummygram-stable-v1.json",
			"https://github.com.evil.example/github-production-release-asset/1/2",
			"http://objects.githubusercontent.com/github-production-release-asset/1/2",
			"https://name@objects.githubusercontent.com/github-production-release-asset/1/2",
			"https://objects.githubusercontent.com:444/github-production-release-asset/1/2" }) {
		check();
		network.last->redirected(QUrl(url));
		Check(network.last->error() == QNetworkReply::OperationCanceledError, url);
	}
}

void TestTransport() {
	auto temp = QTemporaryDir();
	Check(temp.isValid(), "temporary download directory");
	if (!temp.isValid()) {
		return;
	}
	auto network = Network();
	auto ready = QString();
	auto progress = qint64(0);
	const auto start = [&] {
		DownloadGithubRelease(network, Example(), temp.path(), [&](qint64 have, qint64 size) {
			Check(have <= size && size == 6, "bounded progress");
			progress = have;
		}, [&](QString path) { ready = path; });
	};
	start();
	network.last->respond(200, "abc");
	Check(ready.isEmpty() && progress == 3, "partial download not promoted");
	start();
	Check(network.last->request().rawHeader("Range") == "bytes=3-", "resume offset");
	network.last->respond(206, "def", "bytes 3-5/6", "3");
	Check(Read(ready, 6) == "abcdef" && progress == 6, "matching range appended");
	Check(QFile::remove(ready), "retire complete fixture");
	start();
	network.last->respond(200, "xyz");
	start();
	network.last->respond(200, "abcdef", {}, "6");
	Check(Read(ready, 6) == "abcdef", "full response replaces partial file");
	Check(QFile::remove(ready), "retire restarted fixture");
	start();
	network.last->respond(200, "ab");
	start();
	network.last->respond(206, "cdef", "bytes 1-4/6");
	Check(ready.isEmpty(), "wrong range rejected");
	start();
	Check(!network.last->request().hasRawHeader("Range"), "bad partial discarded");
	network.last->respond(200, "abcdefg");
	Check(ready.isEmpty(), "more bytes than announced");
	start();
	network.last->respond(200, "abcdef", {}, "5");
	Check(ready.isEmpty(), "wrong content length");
	start();
	network.last->respond(404, "abcdef");
	Check(ready.isEmpty(), "missing package");
	auto completed = false;
	{
		auto cancelled = Network();
		DownloadGithubRelease(
			cancelled,
			Example(),
			temp.path(),
			[](qint64, qint64) {},
			[&](QString) { completed = true; });
	}
	QCoreApplication::processEvents();
	Check(!completed, "cancellation drops the completion callback");
}

} // namespace

int main(int argc, char *argv[]) {
	auto app = QCoreApplication(argc, argv);
	const auto args = app.arguments();
	if ((args.size() == 4 || args.size() == 5) && args[1] == "--verify") {
		return VerifyPackage(args[2], args[3], args.value(4)) ? 0 : 1;
	} else if (args.size() == 3 && args[1] == "--distribution") {
		auto release = GithubRelease();
		release.tag = 'v' + QString::fromLatin1(Core::ClientVersionStr);
		release.build = Core::UpdateBuild;
		return ValidGithubDistribution(args[2], release) ? 0 : 1;
	} else if (args.size() != 1) {
		return 2;
	}
	TestIndex();
	TestDiscovery();
	TestTransport();
	std::cout << "GitHub updates: " << Checks << " checks, "
		<< Failures << " failures.\n";
	return Failures ? 1 : 0;
}
