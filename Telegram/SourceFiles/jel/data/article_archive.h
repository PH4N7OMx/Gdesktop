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
	return wire->match([&](const auto &data) -> std::optional<Message> {
		if constexpr (requires { data.vblocks(); }) {
			if (!data.vphotos() && !data.vdocuments()) {
				return convert(data);
			}
		}
		return std::nullopt;
	});
}

} // namespace JelMapper
