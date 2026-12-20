// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/utils/message_text.h"

#include "lang_auto.h"
#include "jel/jel_settings.h"
#include <QtCore/QLocale>
#include <QtCore/QRegularExpression>

namespace {

const auto kZalgoPattern = QStringLiteral(
	"\\p{Mn}{3,}|[\\x{202A}-\\x{202E}\\x{2066}-\\x{2069}\\x{200E}\\x{200F}\\x{061C}]");

QString getLocalizedAt() {
	return tr::lng_mediaview_date_time(
		tr::now,
		lt_date,
		"",
		lt_time,
		"");
}

} // namespace

QString formatDateTime(const QDateTime &date) {
	const auto locale = QLocale::system();
	const auto datePart = locale.toString(date.date(), QLocale::ShortFormat);
	const auto timePart = locale.toString(date, "HH:mm:ss");

	return datePart + getLocalizedAt() + timePart;
}

QString formatMessageTime(const QTime &time) {
	const auto &settings = JelSettings::getInstance();

	const auto format =
		settings.showMessageSeconds()
			? (QLocale().timeFormat(QLocale::ShortFormat).contains("AP")
				   ? "h:mm:ss AP"
				   : "HH:mm:ss")
			: QLocale().timeFormat(QLocale::ShortFormat);

	return QLocale().toString(
		time,
		format
	);
}

QString filterZalgo(const QString &text) {
	static const auto regex = QRegularExpression(
		kZalgoPattern,
		QRegularExpression::UseUnicodePropertiesOption);

	auto match = regex.match(text);
	if (!match.hasMatch()) {
		return text;
	}

	QString output;
	output.reserve(text.length());
	int lastEnd = 0;

	auto it = regex.globalMatch(text);
	while (it.hasNext()) {
		match = it.next();
		output.append(text.mid(lastEnd, match.capturedStart() - lastEnd));
		const int matchLength = match.capturedLength();
		for (int i = 0; i < matchLength; i++) {
			output.append(QChar(0x2060));
		}
		lastEnd = match.capturedEnd();
	}
	output.append(text.mid(lastEnd));

	return output;
}
