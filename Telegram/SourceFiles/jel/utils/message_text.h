// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "base/basic_types.h"
#include <QtCore/QDateTime>

QString formatDateTime(const QDateTime &date);
QString formatMessageTime(const QTime &time);

QString filterZalgo(const QString &text);
