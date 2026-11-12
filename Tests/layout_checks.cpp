#include "EditorLayout.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace WinUI;

static void require (bool ok, const std::string& m) { if (! ok) throw std::runtime_error (m); }

static bool inside (R r) { return r.x >= 0 && r.y >= 0 && r.x + r.w <= designWidth && r.y + r.h <= designHeight; }
static bool overlap (R a, R b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

int main()
{
    try {
        require (windowWidth (1.0f) == 804 && windowHeight (1.0f) == 489, "100% must be 804 x 489 (XP 96 DPI)");
        require (windowWidth (2.0f) == designWidth && windowHeight (2.0f) == designHeight, "200% = design size");
        require (validScale (std::numeric_limits<float>::quiet_NaN()) == defaultScale, "NaN scale");
        require (validScale (0.1f) == minimumScale && validScale (9.0f) == maximumScale, "scale clamp");
        for (int percent : scalePercents) {
            const float s = static_cast<float> (percent) / 100.0f;
            const auto p = fit (windowWidth (s), windowHeight (s));
            require (std::abs (scaleForFactor (p.factor) - s) < 0.01f, "scale round trip " + std::to_string (percent));
            require (std::abs (p.x) < 1.0f && std::abs (p.y) < 1.0f, "no letterbox at exact sizes");
        }
        for (int w = 804; w <= 1608; ++w) {
            const auto p = fit (w, static_cast<int> (std::lround (w * 978.0 / 1608.0)));
            require (p.factor * designWidth <= static_cast<float> (w) + 0.01f, "content wider than window");
            require (p.x >= -0.01f && p.y >= -0.01f, "negative letterbox");
        }
        const auto wide = fit (2000, 489);
        require (wide.x > 0.0f && std::abs (wide.y) < 0.01f, "wide host letterboxes horizontally");

        std::vector<R> controls { L::titleBar, L::menuBar, L::toolbar, L::leftPanel, L::presetCombo, L::presetList,
                                  L::saveButton, L::deleteButton, L::graphPlot, L::levelsGroup, L::aboutGroup,
                                  L::paramsGroup, L::extraGroup, L::detectorCombo, L::bypassButton };
        for (auto r : controls) require (inside (r), "control outside design area");
        require (! overlap (L::saveButton, L::deleteButton), "preset buttons overlap");
        require (! overlap (L::presetCombo, L::presetList), "preset combo overlaps list");
        for (size_t i = 0; i + 1 < L::faderCentres.size(); ++i) {
            const R a { L::faderCentres[i] - L::faderWidth / 2, L::faderTop, L::faderWidth, L::faderHeight };
            const R b { L::faderCentres[i + 1] - L::faderWidth / 2, L::faderTop, L::faderWidth, L::faderHeight };
            require (! overlap (a, b), "fader hit regions overlap");
            require (a.x > L::paramsGroup.x && b.x + b.w < L::paramsGroup.x + L::paramsGroup.w, "fader outside its group");
        }
        for (size_t i = 0; i < L::toolCentres.size(); ++i) {
            const R t { L::toolCentres[i] - L::toolWidth / 2, L::toolTop, L::toolWidth, L::toolHeight };
            require (inside (t) && t.x + t.w <= L::toolSeparatorX, "toolbar button past separator");
            if (i + 1 < L::toolCentres.size())
                require (t.x + t.w <= L::toolCentres[i + 1] - L::toolWidth / 2, "toolbar buttons overlap");
        }
        require (L::bypassButton.x > L::toolSeparatorX, "bypass button left of separator");
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
    std::cout << "PASS: scales 100-200%, 805 window widths, letterboxing, control placement\n";
    return 0;
}
