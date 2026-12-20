#include "jel/settings/settings_file.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QTemporaryDir>

#include <cstdio>
#include <cstdlib>

namespace {

void Check(bool value) {
	if (!value) {
		std::abort();
	}
}

void Write(const QString &path, const QByteArray &bytes) {
	auto file = QFile(path);
	Check(file.open(QIODevice::WriteOnly));
	Check(file.write(bytes) == bytes.size());
}

QByteArray Read(const QString &path) {
	auto file = QFile(path);
	Check(file.open(QIODevice::ReadOnly));
	return file.readAll();
}

} // namespace

int main() {
	using File = Jel::Settings::File;
	const auto dir = QTemporaryDir();
	Check(dir.isValid());
	const auto path = dir.filePath(QStringLiteral("jel_settings.json"));
	const auto backup = path + QStringLiteral(".bak");
	const auto legacy = dir.filePath(QStringLiteral("ayu_settings.json"));
	const auto first = QByteArray(R"({"sendReadMessages":false})");
	const auto second = QByteArray(R"({"sendReadMessages":true})");
	auto loaded = QByteArray();
	const auto decode = [&](const QByteArray &bytes) {
		if (!QJsonDocument::fromJson(bytes).isObject()) {
			return false;
		}
		loaded = bytes;
		return true;
	};
	auto file = File(path, legacy);
	Check(file.load(decode) == File::Result::Missing);
	Write(legacy, first);
	Check(file.load(decode) == File::Result::Recovered);
	Check(loaded == first && Read(path) == first && Read(legacy) == first);
	Check(file.save(second) && Read(backup) == first);
	Write(path, "{");
	Check(!file.save(first) && Read(backup) == first);
	auto restart = File(path, legacy);
	Check(restart.load(decode) == File::Result::Recovered);
	Check(Read(path) == first && Read(backup) == first);
	Check(restart.save(second));
	Check(QFile::remove(backup) && QDir().mkdir(backup));
	Check(!restart.save(first) && Read(path) == second);
	Check(QDir().rmdir(backup));
	Check(QFile::remove(path) && QDir().mkdir(path));
	Write(backup, second);
	Check(restart.load(decode) == File::Result::RestoreFailed);
	Check(loaded == second && !restart.save(first) && Read(backup) == second);
	Check(QDir().rmdir(path) && QFile::remove(legacy));
	Write(backup, "[]");
	Write(path, "{");
	Check(restart.load(decode) == File::Result::Damaged);
	Check(Read(path) == "{" && Read(backup) == "[]");
	std::puts("Settings recovery, backup, legacy, restart and I/O failure checks passed.");
}
