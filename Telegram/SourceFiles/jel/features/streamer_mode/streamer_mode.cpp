// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026

#include "jel/features/streamer_mode/streamer_mode.h"

#include "core/version.h"
#include "jel/jel_settings.h"
#include "jel/features/streamer_mode/platform/platform_streamer_mode.h"

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

namespace JelFeatures::StreamerMode {

bool isEnabled() {
	return JelSettings::getInstance().streamerMode();
}

rpl::producer<QString> windowTitle(rpl::producer<QString> title) {
	return rpl::combine(
		std::move(title),
		JelSettings::getInstance().streamerModeValue()
	) | rpl::map([](const QString &text, bool streaming) {
		return streaming ? AppName.utf16() : text;
	}) | rpl::distinct_until_changed();
}

namespace {

constexpr auto kStreamReason = "JelStreamerModeHidden";
constexpr auto kContentReason = "JelProtectedContent";

void ApplyWindow(not_null<QWidget*> window, bool streaming) {
	if (!window->internalWinId()) {
		return;
	}
	const auto content = window->property(kContentReason).toBool();
	Platform::SetWindowCaptureExcluded(window, streaming || content);
	if (window->property(kStreamReason).toBool() != streaming) {
		window->setProperty(kStreamReason, streaming);
	}
}

} // namespace

void apply(bool enabled) {
	for (const auto window : QApplication::topLevelWidgets()) {
		if (enabled || window->property(kStreamReason).toBool()) {
			ApplyWindow(window, enabled);
		}
	}
}

void hideWidgetWindow(QWidget *widget) {
	ApplyWindow(widget->window(), true);
}

void refreshWindow(QWidget *window) {
	const auto streaming = isEnabled();
	if (streaming || window->property(kStreamReason).toBool()
		|| window->property(kContentReason).toBool()) {
		ApplyWindow(window, streaming);
	}
}

void setContentProtection(QWidget *window, bool protectedContent) {
	window->setProperty(kContentReason, protectedContent);
	ApplyWindow(window, isEnabled());
}

} // namespace JelFeatures::StreamerMode
