#include "jel/settings/settings_file.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSaveFile>

#include <utility>

namespace Jel::Settings {
namespace {

bool Read(const QString &path, QByteArray &bytes) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return false;
	}
	bytes = file.readAll();
	return file.error() == QFileDevice::NoError && bytes.size() == file.size();
}

bool Write(const QString &path, const QByteArray &bytes) {
	auto file = QSaveFile(path);
	return QDir().mkpath(QFileInfo(path).absolutePath())
		&& file.open(QIODevice::WriteOnly)
		&& file.write(bytes) == bytes.size()
		&& file.commit();
}

} // namespace

File::File(QString path, QString legacy)
: _path(std::move(path))
, _legacy(std::move(legacy)) {
}

File::Result File::load(const std::function<bool(const QByteArray&)> &decode) {
	_primary.clear();
	_validated = false;
	_readable = !QFileInfo::exists(_path);
	auto found = false;
	const auto suffix = QStringLiteral(".bak");
	for (const auto &path : { _path, _path + suffix, _legacy, _legacy + suffix }) {
		if (!QFileInfo::exists(path)) {
			continue;
		}
		found = true;
		auto bytes = QByteArray();
		if (!Read(path, bytes)) {
			continue;
		}
		if (path == _path) {
			_readable = true;
			_primary = bytes;
		}
		if (!decode(bytes)) {
			continue;
		}
		if (path == _path) {
			_validated = true;
			return Result::Loaded;
		}
		return save(bytes) ? Result::Recovered : Result::RestoreFailed;
	}
	return found ? Result::Damaged : Result::Missing;
}

bool File::save(const QByteArray &data) {
	if (!_readable || data.isEmpty()) {
		return false;
	}
	if (QFileInfo::exists(_path)) {
		auto current = QByteArray();
		if (!Read(_path, current) || current != _primary) {
			return false;
		}
		if (_validated) {
			if (data == current) {
				return true;
			}
			if (!Write(_path + QStringLiteral(".bak"), current)) {
				return false;
			}
		}
	}
	if (!Write(_path, data)) {
		return false;
	}
	_primary = data;
	_validated = true;
	return true;
}

} // namespace Jel::Settings
