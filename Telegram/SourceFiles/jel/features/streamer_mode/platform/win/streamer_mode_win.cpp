// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026

#include "jel/features/streamer_mode/platform/win/streamer_mode_win.h"

#include "platform/platform_specific.h"

namespace JelFeatures::StreamerMode::Platform {

void SetWindowCaptureExcluded(
		not_null<QWidget*> widget,
		bool excluded) {
	::Platform::SetWindowScreenshotProtection(widget, excluded);
}

} // namespace JelFeatures::StreamerMode::Platform
