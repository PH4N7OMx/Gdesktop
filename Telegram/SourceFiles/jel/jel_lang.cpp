// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "jel/jel_lang.h"

#include "qjsondocument.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "lang/lang_instance.h"
#include "storage/localstorage.h"

#include <QDir>
#include <QFile>

// hard-coded languages
std::map<QString, QString> langMapping = {
	{"pt-br", "pt"},
	{"zh-hans-beta", "zh-hans"},
	{"zh-hant-beta", "zh-hant"},
	{"zh-hans-raw", "zh-hans"},
	{"zh-hant-raw", "zh-hant"},
};

constexpr auto postfixes = {
	"zero",
	"one",
	"two",
	"few",
	"many",
	"other"
};

JelLanguage *JelLanguage::instance = nullptr;

JelLanguage::JelLanguage() = default;

void JelLanguage::init() {
	if (!instance) {
		instance = new JelLanguage;
		Lang::GetInstance().updated(
		) | rpl::on_next([] {
			const auto id = Lang::GetInstance().id();
			const auto baseId = Lang::GetInstance().baseId();
			if (!id.isEmpty() && instance) {
				instance->loadCachedLanguage();
				instance->fetchLanguage(id, baseId);
			}
		}, instance->_lifetime);
	}
	instance->loadCachedLanguage();
}

JelLanguage *JelLanguage::currentInstance() {
	return instance;
}

QString JelLanguage::getCacheDir() const {
	return cWorkingDir() + u"tdata/jel/languages/"_q;
}

QString JelLanguage::getCachePath(const QString &langId) const {
	return getCacheDir() + langId + u".json"_q;
}

void JelLanguage::loadCachedLanguage() {
	const auto langPackId = Lang::GetInstance().id();
	const auto langPackBaseId = Lang::GetInstance().baseId();
	auto &language = Lang::GetInstance();
	language.resetValue("jel_CreationDateUserConfirmed");
	language.resetValue("jel_CreationDateSelfConfirmed");
	const auto pluginStrings = std::map<QString, QString>{
		{ u"jel_UpdateGummyGram"_q, u"Обновить GummyGram"_q },
		{ u"jel_UpdateAvailable"_q, u"Доступна версия {version}"_q },
		{ u"jel_DownloadUpdate"_q, u"Скачать обновление"_q },
		{ u"jel_ReleaseNotes"_q, u"Что нового"_q },
		{ u"jel_UpdateProxy"_q, u"Обновления недоступны через MTProto-прокси"_q },
		{ u"jel_UpdateBusy"_q, u"Обновление готово. Заверши звонок, запись, передачу файлов или экспорт и попробуй снова."_q },
		{ u"jel_SwitchStyle"_q, u"Стиль переключателей"_q },
		{ u"jel_SwitchStyleClassic"_q, u"Классический"_q },
		{ u"jel_SwitchStyleRounded"_q, u"Скруглённый"_q },
		{ u"jel_SwitchStylePreview"_q, u"Попробуйте переключатели ниже. Стиль применяется сразу."_q },
		{ u"jel_TranslatorHeader"_q, u"Перевод"_q },
		{ u"jel_JellyConfiguration"_q, u"Настройки плагина"_q },
		{ u"jel_JellyDisabled"_q, u"Выключен"_q },
		{ u"jel_JellyDocumentation"_q, u"Документация JellyPlugins"_q },
		{ u"jel_JellyEmpty"_q, u"Плагинов пока нет. Выбери файл .jelly для установки."_q },
		{ u"jel_JellyEnable"_q, u"Включить"_q },
		{ u"jel_JellyInstall"_q, u"Установить плагин"_q },
		{ u"jel_JellyInstallNotice"_q, u"Установка не запускает плагин. Обновление выключит его и сбросит права доступа."_q },
		{ u"jel_JellyInvalidPackage"_q, u"Не удалось прочитать пакет плагина (максимум 1 МиБ)."_q },
		{ u"jel_JellyLog"_q, u"Журнал действий"_q },
		{ u"jel_JellyPlugins"_q, u"Плагины"_q },
		{ u"jel_JellyRemove"_q, u"Удалить плагин"_q },
		{ u"jel_JellyRunning"_q, u"Работает"_q },
		{ u"jel_JellyStopAll"_q, u"Остановить все плагины"_q },
		{ u"jel_JellyV2Account"_q, u"Аккаунт: "_q },
		{ u"jel_JellyV2Activating"_q, u"Активируется"_q },
		{ u"jel_JellyV2Affected"_q, u"Плагинов с общим режимом в этом аккаунте: "_q },
		{ u"jel_JellyV2Allow"_q, u"Разрешить"_q },
		{ u"jel_JellyV2AppOpen"_q, u"Плагины работают, пока открыт GummyGram."_q },
		{ u"jel_JellyV2ClearRules"_q, u"Удалить все правила доступа"_q },
		{ u"jel_JellyV2Deny"_q, u"Запретить"_q },
		{ u"jel_JellyV2Disable"_q, u"Выключить"_q },
		{ u"jel_JellyV2Failed"_q, u"Остановлен с ошибкой"_q },
		{ u"jel_JellyV2FullNotice"_q, u"Разрешить отправку текста и чтение истории чатов без подтверждения? Сохранённые запреты останутся в силе."_q },
		{ u"jel_JellyV2FuturePlugins"_q, u"Новые плагины с общим режимом получат этот доступ после включения."_q },
		{ u"jel_JellyV2GlobalMode"_q, u"Общий режим доступа"_q },
		{ u"jel_JellyV2GlobalNotice"_q, u"Для всех аккаунтов. Отдельные настройки плагина имеют приоритет."_q },
		{ u"jel_JellyV2LocalPackage"_q, u"Автор не проверен"_q },
		{ u"jel_JellyV2Declared"_q, u"Заявлено плагином"_q },
		{ u"jel_JellyV2DeclaredNotice"_q, u"Это описание плагина, а не список разрешений. Доступ определяют выбранный режим и сохранённые правила."_q },
		{ u"jel_JellyV2NoCapabilities"_q, u"Возможности не указаны"_q },
		{ u"jel_JellyV2Send"_q, u"Отправка текстовых сообщений"_q },
		{ u"jel_JellyV2Read"_q, u"Чтение истории чатов"_q },
		{ u"jel_JellyV2Storage"_q, u"Локальное хранение данных плагина"_q },
		{ u"jel_JellyV2Schedule"_q, u"Выполнение действий по расписанию"_q },
		{ u"jel_JellyV2Effective"_q, u"Фактический доступ: "_q },
		{ u"jel_JellyV2Installed"_q, u"Уже установлен: "_q },
		{ u"jel_JellyV2SamePackage"_q, u"Эта версия плагина уже установлена."_q },
		{ u"jel_JellyV2Replace"_q, u"Заменить плагин"_q },
		{ u"jel_JellyV2PackageChanged"_q, u"Установленный плагин изменился. Откройте его карточку заново."_q },
		{ u"jel_JellyV2InheritedFull"_q, u"Плагин наследует полный доступ. После включения он сможет читать историю чатов и отправлять сообщения без подтверждения."_q },
		{ u"jel_JellyV2InvalidSettings"_q, u"Введите корректный объект JSON."_q },
		{ u"jel_JellyV2ChatId"_q, u"ID чата: "_q },
		{ u"jel_JellyV2ModeAsk"_q, u"Всегда спрашивать"_q },
		{ u"jel_JellyV2ModeFull"_q, u"Полный доступ"_q },
		{ u"jel_JellyV2ModeInherit"_q, u"Как в общих настройках"_q },
		{ u"jel_JellyV2ModeNotice"_q, u"Сохранённые запреты действуют во всех режимах."_q },
		{ u"jel_JellyV2ModeRemember"_q, u"По сохранённым правилам"_q },
		{ u"jel_JellyV2NeedsApproval"_q, u"Нужно подтверждение: Плагины → Ожидающие действия."_q },
		{ u"jel_JellyV2NextRun"_q, u"Следующий запуск: "_q },
		{ u"jel_JellyV2NoPending"_q, u"Нет действий, требующих подтверждения."_q },
		{ u"jel_JellyV2NoPreview"_q, u"Предпросмотр ссылок отключён"_q },
		{ u"jel_JellyV2NoRules"_q, u"Сохранённых правил нет. Действует выбранный режим доступа."_q },
		{ u"jel_JellyV2Notify"_q, u"Обычные настройки уведомлений"_q },
		{ u"jel_JellyV2Pending"_q, u"Ожидающие действия"_q },
		{ u"jel_JellyV2PluginMode"_q, u"Доступ плагина"_q },
		{ u"jel_JellyV2ReadHistory"_q, u"Прочитать историю чата. Максимум сообщений: "_q },
		{ u"jel_JellyV2RememberChat"_q, u"Разрешить любой текст в этом чате с теми же уведомлениями"_q },
		{ u"jel_JellyV2RememberExact"_q, u"Запомнить решение для этого действия"_q },
		{ u"jel_JellyV2RememberNotice"_q, u"Сохранённое разрешение при необходимости включает режим правил. При закрытии окна запрос остаётся в ожидании."_q },
		{ u"jel_JellyV2RemoveData"_q, u"Также удалить настройки и данные. Права доступа удаляются всегда."_q },
		{ u"jel_JellyV2RequestedBy"_q, u"Плагин: "_q },
		{ u"jel_JellyV2ReviewAction"_q, u"Подтверждение действия"_q },
		{ u"jel_JellyV2Rollback"_q, u"Вернуть предыдущую версию"_q },
		{ u"jel_JellyV2RollbackNotice"_q, u"Вернуть предыдущую версию и её данные? Права доступа сбросятся. Плагин нужно будет включить заново."_q },
		{ u"jel_JellyV2Rules"_q, u"Правила доступа"_q },
		{ u"jel_JellyV2SendText"_q, u"Отправить этот текст:"_q },
		{ u"jel_JellyV2SettingsNotice"_q, u"Настройки в JSON. Сохранение перезапустит включённый плагин."_q },
		{ u"jel_JellyV2Silent"_q, u"Отправить без уведомления"_q },
		{ u"jel_JellyV2Starting"_q, u"Запускается"_q },
		{ u"jel_JellyV2Stopping"_q, u"Останавливается"_q },
		{ u"jel_JellyV2Waiting"_q, u"Ожидает подтверждения"_q },
		{ u"jel_JellyViewCode"_q, u"Посмотреть код"_q },
		{ u"jel_CollapseDuplicates"_q, u"Сворачивать повторы (xN)"_q },
		{ u"jel_CollapseDuplicatesDescription"_q, u"Объединяет подряд идущие одинаковые текстовые сообщения в одно (xN). Нажмите ПКМ по сообщению, чтобы развернуть или свернуть повторы."_q },
		{ u"jel_DeleteAllDuplicates"_q, u"Удалить все повторы"_q },
		{ u"jel_DeleteAllDuplicatesCount#one"_q, u"Удалить повтор ({count})"_q },
		{ u"jel_DeleteAllDuplicatesCount#few"_q, u"Удалить все повторы ({count})"_q },
		{ u"jel_DeleteAllDuplicatesCount#many"_q, u"Удалить все повторы ({count})"_q },
		{ u"jel_DeleteAllDuplicatesCount#other"_q, u"Удалить все повторы ({count})"_q },
		{ u"jel_ExpandDuplicates#one"_q, u"Развернуть повтор ({count})"_q },
		{ u"jel_ExpandDuplicates#few"_q, u"Развернуть повторы ({count})"_q },
		{ u"jel_ExpandDuplicates#many"_q, u"Развернуть повторы ({count})"_q },
		{ u"jel_ExpandDuplicates#other"_q, u"Развернуть повторы ({count})"_q },
		{ u"jel_CollapseDuplicatesGroup#one"_q, u"Свернуть повтор ({count})"_q },
		{ u"jel_CollapseDuplicatesGroup#few"_q, u"Свернуть повторы ({count})"_q },
		{ u"jel_CollapseDuplicatesGroup#many"_q, u"Свернуть повторы ({count})"_q },
		{ u"jel_CollapseDuplicatesGroup#other"_q, u"Свернуть повторы ({count})"_q },
		{ u"jel_DuplicatesTooltip#one"_q, u"{count} повторяющееся сообщение · ПКМ, чтобы развернуть"_q },
		{ u"jel_DuplicatesTooltip#few"_q, u"{count} повторяющихся сообщения · ПКМ, чтобы развернуть"_q },
		{ u"jel_DuplicatesTooltip#many"_q, u"{count} повторяющихся сообщений · ПКМ, чтобы развернуть"_q },
		{ u"jel_DuplicatesTooltip#other"_q, u"{count} повторяющихся сообщений · ПКМ, чтобы развернуть"_q },
		{ u"jel_SearchFilters"_q, u"Фильтры поиска"_q },
		{ u"jel_SearchFilterSortNewest"_q, u"Сначала новые"_q },
		{ u"jel_SearchFilterSortOldest"_q, u"Сначала старые"_q },
		{ u"jel_SearchFilterMedia"_q, u"Тип сообщений"_q },
		{ u"jel_SearchFilterMediaAll"_q, u"Все сообщения"_q },
		{ u"jel_SearchFilterMediaPhotos"_q, u"Фото"_q },
		{ u"jel_SearchFilterMediaVideos"_q, u"Видео"_q },
		{ u"jel_SearchFilterMediaFiles"_q, u"Файлы"_q },
		{ u"jel_SearchFilterMediaLinks"_q, u"Ссылки"_q },
		{ u"jel_SearchFilterMediaVoice"_q, u"Голосовые и кружочки"_q },
		{ u"jel_SearchFilterMediaMusic"_q, u"Музыка"_q },
		{ u"jel_SearchFilterMediaGifs"_q, u"GIF"_q },
		{ u"jel_SearchFilterMediaPinned"_q, u"Закреплённые"_q },
		{ u"jel_SearchFilterMediaPolls"_q, u"Опросы"_q },
		{ u"jel_SearchFilterDate"_q, u"Период"_q },
		{ u"jel_SearchFilterDateAny"_q, u"За всё время"_q },
		{ u"jel_SearchFilterDateToday"_q, u"Сегодня"_q },
		{ u"jel_SearchFilterDate7Days"_q, u"Последние 7 дней"_q },
		{ u"jel_SearchFilterDate30Days"_q, u"Последние 30 дней"_q },
		{ u"jel_SearchFilterDateYear"_q, u"Последний год"_q },
		{ u"jel_SearchFilterDateCustom"_q, u"Выбрать дату или период…"_q },
		{ u"jel_SearchFilterSender"_q, u"Отправитель"_q },
		{ u"jel_SearchFilterSenderAll"_q, u"Все отправители"_q },
		{ u"jel_SearchFilterSenderMine"_q, u"Только мои сообщения"_q },
		{ u"jel_SearchFilterSenderPeer"_q, u"От собеседника"_q },
		{ u"jel_SearchFilterApply"_q, u"Применить"_q },
		{ u"jel_SearchFilterReset"_q, u"Сбросить фильтры"_q },
	};
	for (const auto &[key, value] : pluginStrings) {
		language.resetValue(key.toUtf8());
	}
	if (langPackId == u"ru"_q || langPackBaseId == u"ru"_q) {
		for (const auto &[key, value] : pluginStrings) {
			language.applyValue(key.toUtf8(), value.toUtf8());
		}
		language.applyValue(
			"jel_CreationDateUserConfirmed",
			u"**{item1}** создал(а) свой аккаунт **{item2}**."_q.toUtf8());
		language.applyValue(
			"jel_CreationDateSelfConfirmed",
			u"Вы создали свой аккаунт **{item}**."_q.toUtf8());
		language.updatePluralRules();
	}
	auto finalLangPackId = langMapping.contains(langPackId) ? langMapping[langPackId] : langPackId;

	if (finalLangPackId.isEmpty()) {
		finalLangPackId = langPackBaseId;
	}
	if (finalLangPackId.isEmpty()) {
		return;
	}

	const auto cachePath = getCachePath(finalLangPackId);
	QFile file(cachePath);
	if (!file.exists()) {
		const auto legacy = cWorkingDir() + u"tdata/ayu/languages/"_q + finalLangPackId + u".json"_q;
		if (QFile::exists(legacy)) file.setFileName(legacy);
	}
	if (!file.exists()) {
		const auto basePath = getCachePath(langPackBaseId);
		if (!QFile::exists(basePath)) {
			return;
		}
		file.setFileName(basePath);
	}

	if (file.open(QIODevice::ReadOnly)) {
		const auto data = file.readAll();
		file.close();

		QJsonParseError error{};
		const auto doc = QJsonDocument::fromJson(data, &error);
		if (error.error == QJsonParseError::NoError) {
			LOG(("Loading cached GummyGram language: %1").arg(finalLangPackId));
			applyLanguageJson(doc);
		}
	}
}

void JelLanguage::saveCachedLanguage(const QByteArray &json, const QString &langId) {
	const auto cacheDir = getCacheDir();
	QDir().mkpath(cacheDir);

	const auto cachePath = getCachePath(langId);
	QFile file(cachePath);
	if (file.open(QIODevice::WriteOnly)) {
		file.write(json);
		file.close();
		LOG(("Cached GummyGram language: %1").arg(langId));
	}
}

void JelLanguage::fetchLanguage(const QString &id, const QString &baseId) {
	if (_chkReply) {
		_chkReply->disconnect();
		_chkReply->abort();
		_chkReply = nullptr;
	}
	needFallback = false;

	auto finalLangPackId = langMapping.contains(id) ? langMapping[id] : id;
	_currentLangId = finalLangPackId.isEmpty() ? baseId : finalLangPackId;

	if (Core::App().settings().proxy().isEnabled()) {
		const auto proxy = Core::App().settings().proxy().selected();
		if (proxy.type == MTP::ProxyData::Type::Socks5 || proxy.type == MTP::ProxyData::Type::Http) {
			const auto networkProxy = ToNetworkProxy(ToDirectIpProxy(Core::App().settings().proxy().selected()));
			networkManager.setProxy(networkProxy);
		}
	}

	QUrl url;
	const auto targetLangId = (!finalLangPackId.isEmpty() && !needFallback)
		? finalLangPackId
		: (needFallback ? baseId : finalLangPackId);

	url.setUrl(qsl("https://raw.githubusercontent.com/PH4N7OMx/Languages/main/values/langs/%1/Shared.json").arg(
		targetLangId));

	QNetworkRequest req(url);
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	_chkReply = networkManager.get(req);
	connect(_chkReply, SIGNAL(error(QNetworkReply::NetworkError)), this, SLOT(fetchError(QNetworkReply::NetworkError)));
	connect(_chkReply, SIGNAL(finished()), this, SLOT(fetchFinished()));
}

void JelLanguage::fetchFinished() {
	if (!_chkReply) return;

	QString langPackBaseId = Lang::GetInstance().baseId();
	QString langPackId = Lang::GetInstance().id();
	auto statusCode = _chkReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

	if (statusCode == 404 && !langPackId.isEmpty() && !langPackBaseId.isEmpty() && !needFallback) {
		LOG(("GummyGram Language not found! Fallback to main language: %1...").arg(langPackBaseId));
		needFallback = true;
		_chkReply->disconnect();
		fetchLanguage("", langPackBaseId);
	} else {
		const auto result = _chkReply->readAll().trimmed();
		QJsonParseError error{};
		const auto doc = QJsonDocument::fromJson(result, &error);
		if (error.error == QJsonParseError::NoError) {
			saveCachedLanguage(result, _currentLangId);
			applyLanguageJson(doc);
		} else {
			LOG(("Incorrect language JSON File."));
		}

		_chkReply = nullptr;
	}
}

void JelLanguage::fetchError(QNetworkReply::NetworkError e) {
	LOG(("Network error: %1").arg(e));

	if (e == QNetworkReply::NetworkError::ContentNotFoundError) {
		const auto baseId = Lang::GetInstance().baseId();
		const auto id = Lang::GetInstance().id();

		if (!id.isEmpty() && !baseId.isEmpty() && !needFallback) {
			LOG(("GummyGram Language not found! Fallback to main language: %1...").arg(baseId));
			needFallback = true;
			_chkReply->disconnect();
			fetchLanguage("", baseId);
		} else {
			LOG(("GummyGram Language not found!"));
			_chkReply = nullptr;
		}
	}
}

void JelLanguage::applyLanguageJson(QJsonDocument doc) {
	const auto json = doc.object();
	for (const QString &brokenKey : json.keys()) {
		auto normalizedKey = brokenKey;
		normalizedKey.replace(u"AyuGram"_q, u"GummyGram"_q);
		normalizedKey.replace(u"Ayu"_q, u"Jel"_q);
		auto key = qsl("jel_") + normalizedKey;
		auto val = json.value(brokenKey).toString().replace(qsl("&amp;"), qsl("&"));

		if (key.endsWith("_Android")) {
			continue;
		}

		for (const auto &postfix : postfixes) {
			if (key.endsWith(qsl("_") + postfix)) {
				key = key.replace(qsl("_") + postfix, qsl("#") + postfix);
				break;
			}
		}

		if (key.endsWith("_PC")) {
			key = key.replace("_PC", "");
		}

		if (key == u"jel_SettingsWatermark"_q
			|| key == u"jel_ExteraChatsAlert"_q
			|| key == u"jel_PluginsNotAvailable"_q) {
			Lang::GetInstance().resetValue(key.toUtf8());
			continue;
		}
		if (key != u"jel_SupporterPopup"_q
			&& key != u"jel_OfficialResourcePopup"_q) {
			val.replace(u"GummyGram Fork"_q, u"GummyGram"_q);
			val.replace(u"AyuGram"_q, u"GummyGram"_q);
			val.replace(u"Ayu"_q, u"Jel"_q);
		}

		if (val.contains(qsl("%1$d")) && !val.contains(qsl("%2$d"))) {
			val = val.replace(qsl("%1$d"), qsl("{count}"));
		} else if (val.contains(qsl("%1$d")) && val.contains(qsl("%2$d"))) {
			val = val.replace(qsl("%1$d"), qsl("{item1}")).replace(qsl("%2$d"), qsl("{item2}"));
		} else if (val.contains(qsl("%1$s")) && !val.contains(qsl("%2$s"))) {
			val = val.replace(qsl("%1$s"), qsl("{item}"));
		} else if (val.contains(qsl("%1$s")) && val.contains(qsl("%2$s"))) {
			val = val.replace(qsl("%1$s"), qsl("{item1}")).replace(qsl("%2$s"), qsl("{item2}"));
		}

		Lang::GetInstance().resetValue(key.toUtf8());
		Lang::GetInstance().applyValue(key.toUtf8(), val.toUtf8());

		if (brokenKey == u"KeepDeletedMessages"_q) {
			Lang::GetInstance().applyValue("jel_SaveDeletedMessages", val.toUtf8());
		} else if (brokenKey == u"KeepMessagesHistory"_q) {
			Lang::GetInstance().applyValue("jel_SaveMessagesHistory", val.toUtf8());
		} else if (brokenKey == u"SaveForBots"_q) {
			Lang::GetInstance().applyValue("jel_MessageSavingSaveForBots", val.toUtf8());
		} else if (brokenKey == u"MarkReadAfterSend"_q) {
			Lang::GetInstance().applyValue("jel_MarkReadAfterAction", val.toUtf8());
		} else if (brokenKey == u"GhostMode"_q) {
			Lang::GetInstance().applyValue("jel_GhostModeToggle", val.toUtf8());
		} else if (brokenKey == u"GhostModeToggle"_q) {
			Lang::GetInstance().applyValue("jel_GhostMode", val.toUtf8());
		} else if (brokenKey == u"LocalTelegramPremium"_q) {
			Lang::GetInstance().applyValue("jel_LocalPremium", val.toUtf8());
		} else if (brokenKey == u"LocalPremium"_q) {
			Lang::GetInstance().applyValue("jel_LocalTelegramPremium", val.toUtf8());
		}
	}
	Lang::GetInstance().updatePluralRules();
}
