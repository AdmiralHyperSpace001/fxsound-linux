#include "DfxDsp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int channels = 2;
constexpr int bitsPerSample = 32;
constexpr int dspSuccess = 0;
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);

constexpr std::array effects{
    DfxDsp::Fidelity,
    DfxDsp::Ambience,
    DfxDsp::Surround,
    DfxDsp::DynamicBoost,
    DfxDsp::Bass,
};

int parseInteger(const std::string& text, const char* field)
{
    std::size_t end = 0;
    int value = std::stoi(text, &end);
    if (end != text.size())
        throw std::runtime_error(std::string("Invalid ") + field);
    return value;
}

std::vector<float> readInput(const std::filesystem::path& path, int sampleRate)
{
    const auto bytes = std::filesystem::file_size(path);
    constexpr auto frameBytes = channels * sizeof(float);
    if (bytes == 0 || bytes % frameBytes != 0 || bytes / frameBytes > 60u * sampleRate)
        throw std::runtime_error("Input must contain 1 frame to 60 seconds of stereo float PCM");

    std::vector<float> samples(static_cast<std::size_t>(bytes / sizeof(float)));
    std::ifstream input(path, std::ios::binary);
    if (!input.read(reinterpret_cast<char*>(samples.data()), static_cast<std::streamsize>(bytes)))
        throw std::runtime_error("Could not read the input PCM");
    if (!std::all_of(samples.begin(), samples.end(), [](float value) { return std::isfinite(value); }))
        throw std::runtime_error("Input contains a non-finite sample");
    return samples;
}

void applyPreset(DfxDsp& dsp, const std::filesystem::path& path)
{
    if (!std::filesystem::is_regular_file(path) || dsp.loadPreset(path.wstring()) != dspSuccess)
        throw std::runtime_error("Could not load the requested preset");

    // loadPreset reads the stored state. The Windows controller then applies it.
    for (auto effect : effects)
        dsp.setEffectValue(effect, dsp.getEffectValue(effect) * 10.0f);
    for (int band = 1; band < dsp.getNumEqBands(); ++band) {
        dsp.setEqBandFrequency(band, dsp.getEqBandFrequency(band));
        dsp.setEqBandBoostCut(band, dsp.getEqBandBoostCut(band));
    }
}

void configure(DfxDsp& dsp, int argumentCount, const std::filesystem::path* arguments)
{
    const auto mode = arguments[5].string();
    if (mode == "preset" && argumentCount == 7) {
        applyPreset(dsp, arguments[6]);
        dsp.powerOn(true);
    } else if ((mode == "bypass" && argumentCount == 6)
               || (mode == "effects" && argumentCount == 11)) {
        dsp.eqOn(false);
        for (std::size_t index = 0; index < effects.size(); ++index) {
            const int amount = mode == "effects"
                ? parseInteger(arguments[6 + index].string(), "effect amount") : 0;
            if (amount < 0 || amount > 10)
                throw std::runtime_error("Effect amounts must be between 0 and 10");
            dsp.setEffectValue(effects[index], static_cast<float>(amount));
        }
        dsp.powerOn(mode == "effects");
    } else {
        throw std::runtime_error("Expected bypass, preset FILE, or effects with five integer amounts");
    }
}

void render(int argumentCount, const std::filesystem::path* arguments)
{
    const int sampleRate = parseInteger(arguments[1].string(), "sample rate");
    const int blockFrames = parseInteger(arguments[2].string(), "block size");
    if ((sampleRate != 44100 && sampleRate != 48000) || blockFrames < 1 || blockFrames > 16384)
        throw std::runtime_error("Use 44100 or 48000 Hz and block sizes from 1 to 16384 frames");

    const auto& inputPath = arguments[3];
    const auto& outputPath = arguments[4];
    if (std::filesystem::exists(outputPath))
        throw std::runtime_error("Output already exists. Choose a new output path.");
    auto samples = readInput(inputPath, sampleRate);

    DfxDsp dsp;
    if (dsp.setSignalFormat(bitsPerSample, channels, sampleRate, bitsPerSample) != dspSuccess)
        throw std::runtime_error("DfxDsp rejected the signal format");
    configure(dsp, argumentCount, arguments);

    const auto frames = samples.size() / channels;
    for (std::size_t offset = 0; offset < frames;) {
        const auto count = std::min<std::size_t>(blockFrames, frames - offset);
        // The upstream desktop passes its float buffer through this legacy parameter type.
        auto* block = reinterpret_cast<short*>(samples.data() + offset * channels);
        if (dsp.processAudio(block, block, static_cast<int>(count), 0) != dspSuccess)
            throw std::runtime_error("DfxDsp rejected the block at frame " + std::to_string(offset));
        offset += count;
    }
    if (!std::all_of(samples.begin(), samples.end(), [](float value) { return std::isfinite(value); }))
        throw std::runtime_error("DfxDsp returned a non-finite sample");

    std::ofstream output(outputPath, std::ios::binary);
    output.write(reinterpret_cast<const char*>(samples.data()), samples.size() * sizeof(float));
    output.close();
    if (!output)
        throw std::runtime_error("Could not write the output PCM");
}

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t* argv[])
#else
int main(int argc, char* argv[])
#endif
{
    try {
        if (argc < 6) {
            throw std::runtime_error(
                "Usage: fxsound-reference RATE BLOCK INPUT.f32 OUTPUT.f32 "
                "bypass | preset FILE | effects CLARITY AMBIENCE SURROUND DYNAMIC BASS");
        }
        const std::vector<std::filesystem::path> arguments(argv, argv + argc);
        render(argc, arguments.data());
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
