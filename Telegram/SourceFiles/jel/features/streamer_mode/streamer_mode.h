// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "rpl/producer.h"

class QString;
class QWidget;

namespace JelFeatures::StreamerMode {

[[nodiscard]] bool isEnabled();
[[nodiscard]] rpl::producer<QString> windowTitle(rpl::producer<QString> title);
void apply(bool enabled);
void hideWidgetWindow(QWidget *widget);
void refreshWindow(QWidget *window);
void setContentProtection(QWidget *window, bool protectedContent);

} // namespace JelFeatures::StreamerMode
