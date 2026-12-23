#pragma once
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <vector>

struct Note { int pitch; double start, end; float level; };

// audio: mono a 22050 Hz. Usa el modelo Basic Pitch de Spotify.
inline std::vector<Note> detectNotes (Ort::Session& session, std::vector<float> audio, float sens = 0.6f)
{
    const size_t window = 43844, pad = 3840, hop = 142 * 256;   // exacto: si no, las notas se atrasan
    const float onsetThr = 0.7f - 0.5f * sens, frameThr = 0.45f - 0.3f * sens;
    const int minLen = 6;
    const double frameSec = 256.0 / 22050.0;
    const size_t total = audio.size() / 256 + 1;
    audio.insert (audio.begin(), pad, 0.0f);

    std::vector<float> frames, onsets;
    auto mem = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
    const char* in[]  = { "serving_default_input_2:0" };
    const char* out[] = { "StatefulPartitionedCall:1", "StatefulPartitionedCall:2" };
    const int64_t shape[] = { 1, (int64_t) window, 1 };

    for (size_t pos = 0; pos + pad < audio.size(); pos += hop)
    {
        std::vector<float> chunk (window, 0.0f);
        std::copy_n (audio.begin() + pos, std::min (window, audio.size() - pos), chunk.begin());
        auto input = Ort::Value::CreateTensor<float> (mem, chunk.data(), chunk.size(), shape, 3);
        auto result = session.Run (Ort::RunOptions { nullptr }, in, &input, 1, out, 2);
        const float* f = result[0].GetTensorData<float>();
        const float* o = result[1].GetTensorData<float>();
        frames.insert (frames.end(), f + 15 * 88, f + 157 * 88);
        onsets.insert (onsets.end(), o + 15 * 88, o + 157 * 88);
    }

    const int n = (int) std::min (total, frames.size() / 88);
    std::vector<Note> notes;
    for (int p = 0; p < 88; ++p)
    {
        auto on  = [&] (int t) { return onsets[(size_t) t * 88 + p]; };
        auto act = [&] (int t) { return frames[(size_t) t * 88 + p]; };
        auto peak = [&] (int t) { return on (t) >= onsetThr && (t == 0 || on (t) > on (t - 1))
                                         && (t + 1 >= n || on (t) >= on (t + 1)); };
        for (int t = 0; t < n; ++t)
        {
            if (! (peak (t) || act (t) >= frameThr + 0.15f)) continue;
            int end = t + 1, quiet = 0;
            float sum = 0;
            for (; end < n && quiet < 11; ++end)
            {
                if (end > t + 2 && peak (end)) { quiet = 0; break; }
                quiet = act (end) < frameThr ? quiet + 1 : 0;
            }
            const int next = end;
            end -= quiet;
            for (int i = t; i < end; ++i) sum += act (i);
            if (end - t >= minLen)
                notes.push_back ({ p + 21, t * frameSec, end * frameSec, sum / (float) (end - t) });
            t = next - 1;
        }
    }
    return notes;
}
