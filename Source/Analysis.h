#pragma once
#include "Detector.h"
#include <cmath>
#include <string>

// BPM: busca cada cuanto se repiten los golpes. audio a 22050 Hz.
inline double detectBpm (const std::vector<float>& a)
{
    const int hop = 256;
    const double rate = 22050.0 / hop;
    std::vector<double> flux;
    double prev = 0;
    for (size_t i = 0; i + hop <= a.size(); i += hop)
    {
        double e = 0;
        for (size_t j = i; j < i + hop; ++j) e += std::abs (a[j]);
        e = std::log (1.0 + e);
        flux.push_back (std::max (0.0, e - prev));
        prev = e;
    }
    auto corr = [&] (double lag)
    {
        double sum = 0;
        for (size_t i = (size_t) lag + 1; i < flux.size(); ++i)
        {
            const double pos = i - lag;
            const size_t k = (size_t) pos;
            sum += flux[i] * (flux[k] + (pos - k) * (flux[k + 1] - flux[k]));
        }
        return sum;
    };
    double best = 120, bestScore = 0;
    for (double bpm = 70; bpm <= 180; bpm += 0.5)
    {
        const double lag = rate * 60.0 / bpm, d = std::log2 (bpm / 120.0);
        const double score = (corr (lag) + 0.5 * corr (lag * 2) + 0.5 * corr (lag * 4)) * std::exp (-0.5 * d * d);
        if (score > bestScore) { bestScore = score; best = bpm; }
    }
    // Un loop suele durar compases enteros: ajusta si queda muy cerca
    const double seconds = a.size() / 22050.0;
    const double beats = 4.0 * std::round (best * seconds / 240.0);
    if (beats > 0 && std::abs (beats * 60.0 / seconds - best) < best * 0.03)
        best = beats * 60.0 / seconds;
    return std::round (best * 10.0) / 10.0;
}

// Tonalidad: compara las notas con el perfil de cada escala (Krumhansl)
inline std::string detectKey (const std::vector<Note>& notes)
{
    if (notes.empty()) return "-";
    double h[12] = {};
    for (const auto& n : notes) h[n.pitch % 12] += (n.end - n.start) * n.level;
    const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    const double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    double mean = 0, best = -2;
    for (double v : h) mean += v / 12;
    std::string key = "-";
    for (int mode = 0; mode < 2; ++mode)
    {
        const double* profile = mode == 0 ? major : minor;
        double pm = 0;
        for (int i = 0; i < 12; ++i) pm += profile[i] / 12;
        for (int root = 0; root < 12; ++root)
        {
            double num = 0, a = 0, b = 0;
            for (int i = 0; i < 12; ++i)
            {
                const double x = h[(root + i) % 12] - mean, y = profile[i] - pm;
                num += x * y; a += x * x; b += y * y;
            }
            const double r = a > 0 ? num / std::sqrt (a * b) : 0;
            if (r > best) { best = r; key = std::string (names[root]) + (mode == 0 ? " mayor" : " menor"); }
        }
    }
    return key;
}
