#pragma once

#include <array>

namespace Core::Updates {

// The launcher promotes Updater.exe separately. Commit the main image last.
inline constexpr auto kPortableFiles = std::array{
	L"jelly-runtime/jelly-plugin-host.exe",
	L"modules/x64/TelegramWidgetHelper.exe",
	L"modules/x64/d3d/d3dcompiler_47.dll",
	L"GummyGram.exe",
};

} // namespace Core::Updates
