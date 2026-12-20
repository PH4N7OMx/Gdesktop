#include "jel/core/timed_count_down_latch.h"
#include "jel/data/article_archive.h"
#include "jel/features/forward/forward_plan.h"

#include <cassert>
#include <cstdio>
#include <functional>
#include <memory>
#include <ranges>
#include <string>
#include <thread>
#include <variant>

namespace {

namespace ranges = std::ranges;
template <typename T> using Fn = std::function<T>;
template <typename T> using not_null = T;

struct FilePrepareResult {
	std::string caption;
};

struct SendingAlbum {
	struct Item {
		std::shared_ptr<FilePrepareResult> prepared;
	};
	std::vector<Item> items;
	int groupId = 7;
	bool musicPreparedBatching = false;
	bool prepareTogether() const;
	bool preparedBatchReady() const;
	std::shared_ptr<FilePrepareResult> preparedSample() const;
	std::vector<std::shared_ptr<FilePrepareResult>> takePreparedBatch();
};

struct Media {
	int ttl = 0;
	int ttlSeconds() const { return ttl; }
};

struct Peer {
	bool noForwards = false;
	bool isJelNoForwards() const { return noForwards; }
};

struct History {
	Peer *peer = nullptr;
};

struct HistoryItem {
	bool deleted = false;
	bool adminLog = false;
	bool noForwards = false;
	bool hasRich = false;
	Media *mediaPtr = nullptr;
	Peer *fromPeer = nullptr;
	History *historyPtr = nullptr;
	bool isDeleted() const { return deleted; }
	bool isAdminLogEntry() const { return adminLog; }
	bool richPage() const { return hasRich; }
	bool isJelNoForwards() const { return noForwards; }
	Media *media() const { return mediaPtr; }
	Peer *from() const { return fromPeer; }
	History *history() const { return historyPtr; }
};

using HistoryItemsList = std::vector<HistoryItem*>;

#include "forward_under_test.h"

void CheckSourceRestrictions() {
	auto peer = Peer{};
	auto from = Peer{};
	auto history = History{ &peer };
	auto media = Media{};
	auto item = HistoryItem{};
	item.fromPeer = &from;
	item.historyPtr = &history;
	assert(!JelForwardSource::isJelForwardNeeded(&item));
	assert(!JelForwardSource::NeedsCopy(&item));
	item.deleted = true;
	assert(JelForwardSource::isJelForwardNeeded(&item));
	item.deleted = false;
	item.noForwards = true;
	assert(JelForwardSource::isJelForwardNeeded(&item));
	item.noForwards = false;
	media.ttl = 5;
	item.mediaPtr = &media;
	assert(JelForwardSource::isJelForwardNeeded(&item));
	media.ttl = 0;
	item.mediaPtr = nullptr;
	item.adminLog = true;
	item.hasRich = true;
	assert(JelForwardSource::isJelForwardNeeded(&item));
	item.adminLog = false;
	item.hasRich = false;
	from.noForwards = true;
	assert(JelForwardSource::isFullJelForwardNeeded(&item));
	assert(JelForwardSource::NeedsCopy(&item));
	from.noForwards = false;
	peer.noForwards = true;
	assert(JelForwardSource::isFullJelForwardNeeded(&item));
	auto list = HistoryItemsList{ &item };
	assert(JelForwardSource::isJelForwardNeeded(list));
}

void CheckAlbums() {
	auto album = SendingAlbum();
	album.items.resize(3);
	const auto first = std::make_shared<FilePrepareResult>("first");
	const auto last = std::make_shared<FilePrepareResult>("last");
	album.items[0].prepared = first;
	album.items[2].prepared = last;
	assert(!album.prepareTogether());
	assert(album.takePreparedBatch().empty());
	album.musicPreparedBatching = true;
	assert(album.prepareTogether());
	assert(!album.preparedBatchReady());
	assert(album.takePreparedBatch().empty());
	assert(album.preparedSample() == first);
	album.items[1].prepared = std::make_shared<FilePrepareResult>("middle");
	const auto files = album.takePreparedBatch();
	assert(files.size() == 3 && files[0] == first && files[2] == last);
	assert(files[1]->caption == "middle" && album.takePreparedBatch().empty());
}

struct Item {
	int group;
	bool copy;
	std::string caption;
};

void CheckForwarding() {
	const auto items = std::vector<Item>{
		{ 0, false, "before" },
		{ 1, false, "first" },
		{ 1, true, "second" },
		{ 1, false, "third" },
		{ 0, false, "after" },
	};
	const auto ranges = JelForward::Plan(items,
		[](const auto &item) { return item.group; },
		[](const auto &item) { return item.copy; });
	assert((ranges == std::vector<JelForward::Range>{
		{ 0, 1, false }, { 1, 4, true }, { 4, 5, false },
	}));
	for (auto i = ranges[1].from; i != ranges[1].till; ++i) {
		const auto &caption = items[i].caption;
		assert(JelForward::CaptionForCopy(caption, true, false) == caption);
		assert(JelForward::CaptionForCopy(caption, true, true).empty());
		assert(JelForward::CaptionForCopy(caption, false, true) == caption);
	}
	auto media = JelForward::PendingMedia<int>(3);
	assert(media.registerId(11));
	assert(!media.registerId(0));
	assert(media.registerId(13));
	assert(!media.registerId(14));
	assert(!media.finish(99));
	assert(media.finish(13));
	assert(!media.finish(13));
	assert(media.finish(11));
}

void CheckJobs() {
	auto jobs = JelForward::Jobs<int, int, int>();
	assert(jobs.add(1, 10, 101));
	assert(!jobs.add(1, 10, 102));
	assert(!jobs.add(1, 20, 103));
	assert(jobs.add(2, 10, 201));
	assert(jobs.current(1, 10) == 101);
	assert(jobs.finish(1, 10, 101));
	assert(jobs.current(1, 10) == 102);
	assert(!jobs.finish(1, 10, 101));
	auto cancelled = std::vector<int>();
	jobs.stop(1, [&](int job) { cancelled.push_back(job); });
	assert((cancelled == std::vector<int>{ 102, 103 }));
	assert(jobs.current(1, 10) == 0 && jobs.current(2, 10) == 201);
	assert(jobs.add(1, 10, 104));
	assert(!jobs.finish(1, 10, 102));
	assert(jobs.current(1, 10) == 104);
	using namespace std::chrono_literals;
	auto incomplete = TimedCountDownLatch(1);
	assert(WaitForDownload(incomplete, 3s, [] { return true; })
		== DownloadWaitResult::Cancelled);
	assert(WaitForDownload(incomplete, 0ms, {})
		== DownloadWaitResult::TimedOut);
	auto latch = TimedCountDownLatch(2);
	auto worker = std::jthread([&] {
		latch.countDown();
		latch.countDown();
	});
	assert(WaitForDownload(latch, 3s, {}) == DownloadWaitResult::Completed);
}

struct Wire {
	bool images = false;
	bool attachments = false;
	std::vector<std::string> blocks;
	const auto &vblocks() const { return blocks; }
	bool vphotos() const { return images; }
	bool vdocuments() const { return attachments; }
};

struct Input {
	struct Html {};
	struct Markdown {};
	std::variant<Wire, Html, Markdown> value;

	auto match(auto visitor) const {
		return std::visit(visitor, value);
	}
};

struct Page {
	bool part = false;
	std::vector<std::string> blocks;
	struct Original {
		std::optional<Wire> message;
	} original;
};

void CheckArticles() {
	auto full = Page{ false, { "heading", "list[quote[bold]]", "table", "formula" } };
	auto preview = Page{ true, { "heading" } };
	assert(JelMapper::BestArticle(&full, &preview) == &full);
	assert(JelMapper::BestArticle(&preview, &full) == &full);
	auto serialized = std::optional(Input{ Wire{ false, false, full.blocks } });
	auto calls = 0;
	const auto archive = [&](const Page &page) {
		return JelMapper::ArchiveArticle<Wire>(page, [&](const Page &) {
			++calls;
			return serialized;
		}, [](const Wire &input) { return input; });
	};
	assert(!archive(preview));
	preview.original.message = Wire{ false, false, preview.blocks };
	assert(archive(preview)->blocks == preview.blocks && calls == 0);
	assert(archive(full)->blocks == full.blocks && calls == 1);
	serialized = Input{ Wire{ true, false, full.blocks } };
	assert(!archive(full));
	serialized = Input{ Wire{ false, true, full.blocks } };
	assert(!archive(full));
	serialized = Input{ Input::Html() };
	assert(!archive(full));
	serialized = Input{ Input::Markdown() };
	assert(!archive(full));
	serialized.reset();
	assert(!archive(full));
	const auto before = calls;
	full.original.message = Wire{ false, true, full.blocks };
	assert(archive(full)->attachments && calls == before);
}

} // namespace

int main() {
	CheckAlbums();
	CheckForwarding();
	CheckSourceRestrictions();
	CheckJobs();
	CheckArticles();
	std::puts("Forward ranges, album batching, captions, confirmations, cancellation, session teardown, article selection and protected source forwarding passed.");
}
