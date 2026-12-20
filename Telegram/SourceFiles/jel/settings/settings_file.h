#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <functional>

namespace Jel::Settings {

class File final {
public:
	enum class Result {
		Loaded,
		Recovered,
		RestoreFailed,
		Missing,
		Damaged,
	};

	File(QString path, QString legacy);
	[[nodiscard]] Result load(const std::function<bool(const QByteArray&)> &decode);
	[[nodiscard]] bool save(const QByteArray &data);

private:
	QString _path;
	QString _legacy;
	QByteArray _primary;
	bool _validated = false;
	bool _readable = false;

};

} // namespace Jel::Settings
