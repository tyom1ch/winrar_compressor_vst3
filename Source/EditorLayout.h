#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Design coordinates are the pixel coordinates of the reference mockup
// (Assets/source/mockup.png, 1608 x 978). UI scale 100% shows it at half size,
// i.e. 804 x 489 — the size of a real Windows XP window at 96 DPI.
namespace WinUI
{
constexpr int designWidth = 1608, designHeight = 978;
constexpr float baseFactor = 0.5f;                 // design -> window pixels at 100%
constexpr float minimumScale = 1.0f, maximumScale = 2.0f, defaultScale = 1.25f;
constexpr std::array<int, 5> scalePercents { 100, 125, 150, 175, 200 };

inline float validScale (float scale) noexcept
{
    return std::isfinite (scale) ? std::clamp (scale, minimumScale, maximumScale) : defaultScale;
}

inline int windowWidth (float scale) noexcept  { return static_cast<int> (std::lround (designWidth * baseFactor * validScale (scale))); }
inline int windowHeight (float scale) noexcept { return static_cast<int> (std::lround (designHeight * baseFactor * validScale (scale))); }

struct Placement { float factor, x, y; };

// One uniform transform for artwork, controls, text and mouse hit regions.
// Hosts which force another aspect ratio get centred letterboxing.
inline Placement fit (int width, int height) noexcept
{
    const float factor = std::max (0.0f, std::min (static_cast<float> (width) / designWidth,
                                                  static_cast<float> (height) / designHeight));
    return { factor, (static_cast<float> (width) - designWidth * factor) * 0.5f,
                     (static_cast<float> (height) - designHeight * factor) * 0.5f };
}

inline float scaleForFactor (float factor) noexcept { return validScale (factor / baseFactor); }

// Layout rectangles in design coordinates (x, y, w, h), measured on the mockup.
struct R { int x, y, w, h; };
namespace L
{
constexpr R titleBar      { 0, 0, 1608, 66 };
constexpr R menuBar       { 6, 66, 1596, 44 };
constexpr R toolbar       { 6, 110, 1596, 138 };
constexpr std::array<int, 8> toolCentres { 105, 265, 412, 565, 720, 888, 1040, 1182 };
constexpr int toolTop = 114, toolWidth = 138, toolHeight = 130;
constexpr R bypassButton  { 1274, 114, 170, 130 };
constexpr int toolSeparatorX = 1262;

constexpr R leftPanel     { 12, 258, 414, 704 };
constexpr R logo          { 40, 280, 380, 90 };
constexpr R banner        { 25, 381, 390, 112 };
constexpr R presetLabel   { 28, 502, 200, 28 };
constexpr R presetCombo   { 28, 534, 386, 42 };
constexpr R presetList    { 28, 588, 386, 318 };
constexpr R saveButton    { 28, 914, 186, 42 };
constexpr R deleteButton  { 227, 914, 187, 42 };

constexpr R graphPanel    { 430, 262, 535, 378 };
constexpr R graphPlot     { 440, 272, 513, 354 };

constexpr R levelsGroup   { 974, 268, 194, 372 };
constexpr R aboutGroup    { 1182, 268, 408, 372 };

constexpr R paramsGroup   { 437, 664, 858, 298 };
constexpr std::array<int, 5> faderCentres { 522, 693, 865, 1037, 1208 };
constexpr int faderLabelY = 692, faderTop = 728, faderHeight = 156, faderWidth = 92;
constexpr int valueBoxY = 892, valueBoxW = 106, valueBoxH = 44;

constexpr R extraGroup    { 1310, 664, 280, 298 };
constexpr R checkFirst    { 1324, 706, 250, 34 };
constexpr int checkStep = 39;
constexpr R detectorLabel { 1324, 870, 200, 30 };
constexpr R detectorCombo { 1324, 902, 250, 42 };
}
}
