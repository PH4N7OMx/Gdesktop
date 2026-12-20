#pragma once

#include <optional>

namespace JelMapper {

template <typename Page>
[[nodiscard]] Page BestArticle(const Page &full, const Page &preview) {
	return (full && !full->part) ? full : preview;
}

template <typename Message, typename Page, typename Serialize, typename Convert>
[[nodiscard]] auto ArchiveArticle(
		const Page &page,
		Serialize serialize,
		Convert convert) -> std::optional<Message> {
	if (page.original.message) {
		return page.original.message;
	}
	if (page.part || page.blocks.empty()) {
		return std::nullopt;
	}
	const auto wire = serialize(page);
	if (!wire) {
		return std::nullopt;
	}
	const auto &data = wire->data();
	if (data.vphotos() || data.vdocuments()) {
		return std::nullopt;
	}
	return convert(data);
}

} // namespace JelMapper
