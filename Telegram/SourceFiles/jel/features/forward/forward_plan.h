#pragma once

#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace JelForward {

template <typename Account, typename Peer, typename Job>
class Jobs final {
public:
	[[nodiscard]] bool add(Account account, Peer peer, Job job) {
		const auto [i, first] = _active.try_emplace(account);
		i->second[peer].push_back(std::move(job));
		return first;
	}

	[[nodiscard]] Job current(Account account, Peer peer) const {
		const auto i = _active.find(account);
		if (i == _active.end()) {
			return {};
		}
		const auto j = i->second.find(peer);
		return j == i->second.end() ? Job() : j->second.front();
	}

	[[nodiscard]] bool finish(Account account, Peer peer, const Job &job) {
		const auto i = _active.find(account);
		if (i == _active.end()) {
			return false;
		}
		const auto j = i->second.find(peer);
		if (j == i->second.end() || !std::erase(j->second, job)) {
			return false;
		}
		if (j->second.empty()) {
			i->second.erase(j);
		}
		return true;
	}

	template <typename Cancel>
	void stop(Account account, Cancel cancel) {
		auto node = _active.extract(account);
		if (node) {
			for (const auto &[peer, jobs] : node.mapped()) {
				for (const auto &job : jobs) {
					cancel(job);
				}
			}
		}
	}

private:
	std::map<Account, std::map<Peer, std::vector<Job>>> _active;

};

struct Range {
	std::size_t from = 0;
	std::size_t till = 0;
	bool copy = false;

	friend bool operator==(const Range &, const Range &) = default;
};

template <typename Items, typename Group, typename Copy>
[[nodiscard]] std::vector<Range> Plan(
		const Items &items,
		Group group,
		Copy needsCopy) {
	auto result = std::vector<Range>();
	for (auto i = std::size_t(); i < items.size();) {
		const auto from = i;
		const auto album = group(items[i]);
		auto copy = needsCopy(items[i++]);
		while (album && i < items.size() && group(items[i]) == album) {
			copy = copy || needsCopy(items[i]);
			++i;
		}
		if (!result.empty() && result.back().copy == copy) {
			result.back().till = i;
		} else {
			result.push_back({ from, i, copy });
		}
	}
	return result;
}

template <typename Caption>
[[nodiscard]] Caption CaptionForCopy(Caption caption, bool media, bool hide) {
	return (media && hide) ? Caption() : std::move(caption);
}

template <typename Id>
class PendingMedia final {
public:
	explicit PendingMedia(int count) : _remaining(count) {
	}
	[[nodiscard]] bool registerId(Id id) {
		if (_remaining <= 0) {
			return false;
		}
		--_remaining;
		return id && _pending.insert(id).second;
	}
	[[nodiscard]] bool finish(Id id) {
		return _pending.erase(id) != 0;
	}

private:
	int _remaining = 0;
	std::set<Id> _pending;

};

} // namespace JelForward
