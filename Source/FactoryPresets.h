#pragma once
#include <array>

// Built-in presets. Values are in real parameter units (dB, ms, %, choice index).
namespace WinRARPresets
{
struct Factory
{
    const char* name;      // UTF-8
    float threshold, ratio, attack, release, knee;
    bool autogain, limiter, vintage, oversampling;
    int detector, method, dictionary;
    float corruption, recovery, mix, output;
};

// detector: 0 Peak, 1 RMS, 2 Solid. method: 0 store .. 5 best. dictionary: 0 = 128 KB .. 6 = 8 MB.
inline constexpr std::array<Factory, 19> factory { {
    { "По умолчанию",            -18.0f, 4.0f,  10.0f, 100.0f, 6.0f,  true,  false, false, true,  1, 0, 3,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Обычное сжатие",          -20.0f, 3.0f,  15.0f, 150.0f, 6.0f,  true,  false, false, true,  1, 3, 3,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Сильное сжатие",          -30.0f, 8.0f,   5.0f,  80.0f, 3.0f,  true,  false, false, true,  2, 5, 3,   0.0f,  30.0f, 100.0f, -1.0f },
    { "Быстрое сжатие",          -22.0f, 4.0f,   0.5f,  40.0f, 2.0f,  true,  false, false, true,  0, 2, 1,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Для мастеринга",          -10.0f, 1.5f,  30.0f, 300.0f, 12.0f, true,  true,  false, true,  1, 0, 5,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Для 808",                 -16.0f, 6.0f,  20.0f, 200.0f, 4.0f,  true,  true,  true,  true,  0, 1, 4,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Мягкий вокал",            -24.0f, 2.5f,   8.0f, 180.0f, 10.0f, true,  false, true,  true,  1, 0, 3,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Жёсткий вокал",           -28.0f, 6.0f,   2.0f,  90.0f, 3.0f,  true,  false, false, true,  2, 2, 2,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Бас лепим",               -20.0f, 5.0f,  25.0f, 250.0f, 6.0f,  true,  false, true,  true,  1, 1, 5,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Папка Drums",             -25.0f, 5.0f,   3.0f,  70.0f, 4.0f,  true,  false, false, true,  0, 3, 2,  20.0f,  40.0f,  70.0f,  0.0f },
    { "Лоу-фай",                 -30.0f, 10.0f,  1.0f,  60.0f, 0.0f,  true,  false, false, false, 0, 5, 2,  35.0f,  20.0f, 100.0f, -2.0f },
    { "ТД и ТП",                 -35.0f, 20.0f,  0.2f,  50.0f, 0.0f,  true,  true,  false, true,  2, 5, 1,  70.0f,  10.0f, 100.0f, -3.0f },
    { "Битый архив",             -24.0f, 4.0f,   5.0f, 120.0f, 4.0f,  true,  false, false, true,  0, 4, 3, 100.0f,   0.0f, 100.0f,  0.0f },
    { "Запись восстановления",   -22.0f, 4.0f,   5.0f, 120.0f, 4.0f,  true,  false, false, true,  0, 2, 3,  60.0f, 100.0f, 100.0f,  0.0f },
    { "SFX-архив (параллель)",   -35.0f, 10.0f,  1.0f, 100.0f, 2.0f,  true,  false, true,  true,  0, 0, 3,   0.0f,  30.0f,  40.0f,  0.0f },
    { "Склейка шины",            -14.0f, 2.0f,  30.0f, 100.0f, 6.0f,  true,  false, true,  true,  1, 0, 6,   0.0f,  30.0f, 100.0f,  0.0f },
    { "Пробный период 40 дней",  -40.0f, 20.0f,  0.1f,  30.0f, 0.0f,  true,  true,  false, true,  0, 5, 0,  40.0f,  30.0f, 100.0f, -3.0f },
    { "Максимальное сжатие",     -36.0f, 20.0f,  1.0f, 150.0f, 6.0f,  true,  true,  false, true,  2, 5, 4,  10.0f,  50.0f, 100.0f, -2.0f },
    { "Без сжатия",                0.0f, 1.0f,  10.0f, 100.0f, 0.0f,  false, false, false, true,  1, 0, 3,   0.0f,  30.0f, 100.0f,  0.0f },
} };
}
