#pragma once

namespace JelFeatures::MessageShot {

enum RenderPart {
	Date,
	Reactions,
	HeaderDecorations,
};

[[nodiscard]] bool ignoreRender(RenderPart part);
[[nodiscard]] bool isTakingShot();
[[nodiscard]] bool simpleQuotesAndReplies();

} // namespace JelFeatures::MessageShot
