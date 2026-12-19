/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_messages_search_merged.h"

#include "history/history.h"

namespace Api {

MessagesSearchMerged::MessagesSearchMerged(not_null<History*> history)
: _apiSearch(history) {
	if (const auto migrated = history->migrateFrom()) {
		_migratedSearch.emplace(migrated);
	}
	const auto handleFound = [=](bool fromMigrated, const FoundMessages &data) {
		const auto isPrimary = !_migratedSearch
			|| (_request.extraFilters.isOldestFirst() == fromMigrated);
		if (isPrimary) {
			_primaryTotal = data.total;
			_concatedFound.nextToken = data.nextToken;
			addFound(data);
			_isFull = (int(_concatedFound.messages.size()) >= _primaryTotal);
			if (_isFull && _secondaryFirstFound.total >= 0) {
				addFound(_secondaryFirstFound);
				_secondaryFirstFound.messages.clear();
			}
		} else if (_isFull) {
			_secondaryFirstFound.total = data.total;
			addFound(data);
		} else {
			_secondaryFirstFound = data;
		}
		if (_primaryTotal < 0
			|| (_migratedSearch && _secondaryFirstFound.total < 0)) {
			return;
		}
		const auto first = (_concatedFound.total < 0);
		_concatedFound.total = _primaryTotal
			+ (_migratedSearch ? _secondaryFirstFound.total : 0);
		if (first) {
			_newFounds.fire({});
		} else {
			_nextFounds.fire({});
		}
	};

	_apiSearch.messagesFounds(
	) | rpl::on_next([=](const FoundMessages &data) {
		handleFound(false, data);
	}, _lifetime);

	if (_migratedSearch) {
		_migratedSearch->messagesFounds(
		) | rpl::on_next([=](const FoundMessages &data) {
			handleFound(true, data);
		}, _lifetime);
	}
}

void MessagesSearchMerged::disableMigrated() {
	_migratedSearch = std::nullopt;
}

void MessagesSearchMerged::addFound(const FoundMessages &data) {
	for (const auto &message : data.messages) {
		_concatedFound.messages.push_back(message);
	}
}

const FoundMessages &MessagesSearchMerged::messages() const {
	return _concatedFound;
}

const MessagesSearch::Request &MessagesSearchMerged::request() const {
	return _request;
}

void MessagesSearchMerged::clear() {
	_apiSearch.cancel();
	if (_migratedSearch) {
		_migratedSearch->cancel();
	}
	_request = {};
	_concatedFound = {};
	_secondaryFirstFound = {};
	_primaryTotal = -1;
	_isFull = false;
}

void MessagesSearchMerged::search(const Request &search) {
	clear();
	_request = search;
	if (_migratedSearch) {
		_migratedSearch->searchMessages(search);
	}
	_apiSearch.searchMessages(search);
}

void MessagesSearchMerged::searchMore() {
	if (_concatedFound.total <= int(_concatedFound.messages.size())) {
		return;
	}
	if (_migratedSearch && _request.extraFilters.isOldestFirst()) {
		if (_isFull) {
			_apiSearch.searchMore();
		} else {
			_migratedSearch->searchMore();
		}
	} else if (_migratedSearch && _isFull) {
		_migratedSearch->searchMore();
	} else {
		_apiSearch.searchMore();
	}
}

rpl::producer<> MessagesSearchMerged::newFounds() const {
	return _newFounds.events();
}

rpl::producer<> MessagesSearchMerged::nextFounds() const {
	return _nextFounds.events();
}

} // namespace Api
