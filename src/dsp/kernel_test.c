#include "codedefs.h"
#include "pt_defs.h"
#include "c_dsps.h"
#include "c_aural.h"
#include "c_wid.h"
#include "c_lex.h"
#include "c_max.h"
#include "c_play.h"
#include "boardrv1.h"
#include "c_dly1.h"
#include "kernoise.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
typedef long dfx_dsp_word;
typedef unsigned long dfx_dsp_uword;
#endif

_Static_assert(sizeof(dfx_dsp_word) == 4, "DSP parameter words are 32-bit");
_Static_assert(sizeof(float) == 4, "DSP parameter and sample floats are 32-bit");
_Static_assert(offsetof(struct dspAuralStructType, stereo_in_flag) == 4 * sizeof(float),
               "Aural stereo flag must have the Windows word offset");
_Static_assert(offsetof(struct dspAuralStructType, aural_drive) == 20 * sizeof(float),
               "Aural drive must have the Windows word offset");
_Static_assert(offsetof(struct dspWideStructType, intensity) == 20 * sizeof(float),
               "Stereo intensity must have the Windows word offset");
_Static_assert(offsetof(struct dspWideStructType, bypass_flag) == 30 * sizeof(float),
               "Stereo bypass must have the Windows word offset");

_Static_assert(offsetof(struct dspLexStructType, pre_delay) == 30 * sizeof(float),
               "Lex pre-delay must have the Windows word offset");
_Static_assert(offsetof(struct dspMaxiStructType, quantize_on_flag) == 26 * sizeof(float),
               "Maximizer quantize flag must have the Windows word offset");
_Static_assert(offsetof(struct dspPlayStructType, bassboost_on) == 40 * sizeof(float),
               "Play32 bass switch must have the Windows word offset");

enum { channels = 2, frames = 131, playback_frames = 96013 };

static void require(int condition, const char* message)
{
    if (!condition) {
        fprintf(stderr, "%s\n", message);
        exit(EXIT_FAILURE);
    }
}

static void render_aural(float* samples, int block_frames, float rate, float wet)
{
    struct dspAuralStructType parameters = {0};
    struct hardwareMeterValType meters = {0};
    float state[DSPS_NUM_STATE_VARS] = {0};
    float unused_memory = 0.0f;

    require(dspsAuralInit((float*)&parameters, &unused_memory, 0, state,
                          DSPS_INIT_PARAMS | DSPS_INIT_MEMORY, rate) == OKAY,
            "Aural kernel failed to initialize");
    parameters.stereo_in_flag = 1;
    parameters.wet_gain = wet;
    parameters.dry_gain = 1.0f - wet;

    for (int offset = 0; offset < frames;) {
        int count = frames - offset;
        if (count > block_frames)
            count = block_frames;
        dspsAuralProcess32((dfx_dsp_word*)&samples[offset * channels], count,
                            (float*)&parameters, &unused_memory, state, &meters, 0);
        offset += count;
    }
}

static void test_aural(float rate)
{
    float input[channels * frames] = {0.0f};
    float whole[channels * frames];
    float split[channels * frames];

    input[0] = 0.25f;
    memcpy(whole, input, sizeof(input));
    memcpy(split, input, sizeof(input));
    render_aural(whole, frames, rate, 0.4f);
    render_aural(split, 17, rate, 0.4f);
    require(fabsf(whole[0] - input[0]) > 0.01f, "Aural kernel did not change the impulse");
    require(fabsf(whole[2]) > 0.01f, "Aural filter lost its impulse tail");
    require(memcmp(whole, split, sizeof(whole)) == 0, "Aural output changed across block boundaries");
    for (int frame = 0; frame < frames; ++frame) {
        require(isfinite(whole[frame * channels]), "Aural returned a non-finite left sample");
        require(fabsf(whole[frame * channels + 1]) < 1.0e-20f,
                "Aural leaked the left impulse into the right channel");
    }

    render_aural(input, frames, rate, 0.0f);
    require(input[0] == 0.25f, "Aural dry mix changed the impulse amplitude");
    for (int sample = 1; sample < channels * frames; ++sample)
        require(input[sample] == 0.0f, "Aural dry mix introduced additional samples");
}

static void test_widener(float rate)
{
    struct dspWideStructType parameters = {0};
    struct hardwareMeterValType meters = {0};
    float state[DSPS_NUM_STATE_VARS] = {0};
    const dfx_dsp_word memory_words = DSPS_SOFT_MEM_WIDE_LENGTH;
    float* memory = calloc((size_t)memory_words, sizeof(*memory));
    require(memory != NULL, "Could not allocate the widener memory");
    require(dspsWideInit((float*)&parameters, memory, memory_words, state,
                         DSPS_INIT_PARAMS | DSPS_INIT_MEMORY, rate) == OKAY,
            "Stereo widener failed to initialize");
    parameters.stereo_in_flag = 1;
    parameters.intensity = 0.5f;

    float samples[] = {0.4f, -0.2f, 0.2f, 0.2f};
    dspsWideProcess32((dfx_dsp_word*)samples, 2, (float*)&parameters, memory, state, &meters, 0);
    require(fabsf(samples[0] - 0.835f) < 1.0e-6f && fabsf(samples[1] + 0.665f) < 1.0e-6f,
            "Stereo widener did not apply the expected side gain");
    require(fabsf(samples[2] - 0.17f) < 1.0e-6f && fabsf(samples[3] - 0.17f) < 1.0e-6f,
            "Stereo widener changed balance on a centered signal");

    parameters.bypass_flag = 1;
    const float dry[] = {0.3f, -0.1f};
    memcpy(samples, dry, sizeof(dry));
    dspsWideProcess32((dfx_dsp_word*)samples, 1, (float*)&parameters, memory, state, &meters, 0);
    require(memcmp(samples, dry, sizeof(dry)) == 0, "Stereo widener bypass changed the samples");
    free(memory);
}


struct playback_options {
    int bypass;
    int bass;
    int isolated_bass;
};

static void render_playback(float* samples, int frame_count, int block_frames, float rate,
                            struct playback_options options)
{
    const dfx_dsp_word memory_words = DSPS_SOFT_MEM_PLAY_LENGTH;
    enum { stage_count = 5, parameter_stride = 2 * DSPS_MAX_NUM_PARAMS };
    float* memory = calloc((size_t)memory_words, sizeof(*memory));
    float* parameters = calloc(stage_count * parameter_stride, sizeof(*parameters));
    _Alignas(void*) float state[stage_count * DSPS_NUM_STATE_VARS] = {0};
    struct hardwareMeterValType meters = {0};
    require(memory != NULL && parameters != NULL, "Could not allocate Play32 memory");
    ((struct dspPlayStructType*)parameters)->stereo_in_flag = 1;

    require(dspsPlayInit(parameters, memory, memory_words, state,
                         DSPS_INIT_PARAMS | DSPS_INIT_MEMORY, rate) == OKAY,
            "Play32 failed to initialize");
    struct dspPlayStructType* play = (struct dspPlayStructType*)parameters;
    struct dspMaxiStructType* maximizer =
        (struct dspMaxiStructType*)(parameters + 4 * parameter_stride);
    play->bypass_on = options.bypass;
    play->bassboost_on = options.bass;
    // Supply a known bass coefficient to exercise the stage without UI mapping.
    play->b0 = 1.25f;
    // The original dither seed is process-wide; isolate the block-size comparison.
    maximizer->quantize_on_flag = 0;
    if (options.isolated_bass) {
        play->activator_on = 0;
        play->ambience_on = 0;
        play->widener_on = 0;
        maximizer->gain_boost = 1.0f;
    }
    require(maximizer->stereo_in_flag == 1, "Play32 did not propagate the stereo flag");

    for (int offset = 0; offset < frame_count;) {
        int count = frame_count - offset;
        if (count > block_frames)
            count = block_frames;
        dspsPlayProcess32((dfx_dsp_word*)&samples[offset * channels], count,
                          parameters, memory, state, &meters, 0);
        offset += count;
    }

    free(parameters);
    free(memory);
}

static void test_playback(float rate)
{
    const size_t sample_count = (size_t)channels * playback_frames;
    float* whole = calloc(sample_count, sizeof(*whole));
    float* split = calloc(sample_count, sizeof(*split));
    require(whole != NULL && split != NULL, "Could not allocate Play32 impulse");
    whole[0] = split[0] = 0.8f;
    whole[1] = split[1] = -0.35f;
    struct playback_options options = { .bass = 1 };
    render_playback(whole, playback_frames, playback_frames, rate, options);
    render_playback(split, playback_frames, 257, rate, options);
    require(memcmp(whole, split, sample_count * sizeof(*whole)) == 0,
            "Play32 changed output across block boundaries");
    float peak = 0.0f;
    float late_peak = 0.0f;
    for (size_t sample = 0; sample < sample_count; ++sample) {
        require(isfinite(whole[sample]), "Play32 returned a non-finite sample");
        peak = fmaxf(peak, fabsf(whole[sample]));
        if (sample > 4096)
            late_peak = fmaxf(late_peak, fabsf(whole[sample]));
    }
    require(peak > 0.1f && peak < 0.967f, "Play32 maximizer missed the expected peak range");
    require(late_peak > 1.0e-5f, "Play32 lost the reverb tail after the impulse");
    free(split);
    free(whole);

    float bass[frames * channels] = {0.125f, -0.1f};
    float dry[frames * channels];
    memcpy(dry, bass, sizeof(dry));
    render_playback(bass, frames, 31, rate, (struct playback_options){ .bass = 1, .isolated_bass = 1 });
    render_playback(dry, frames, 31, rate, (struct playback_options){ .isolated_bass = 1 });
    float scaled_peak = 0.0f;
    float dry_peak = 0.0f;
    for (int i = 0; i < frames * channels; ++i) {
        scaled_peak = fmaxf(scaled_peak, fabsf(bass[i]));
        dry_peak = fmaxf(dry_peak, fabsf(dry[i]));
    }
    require(dry_peak > 0.1f && fabsf(scaled_peak - dry_peak * 1.25f) < 1.0e-6f,
            "Play32 bass stage did not apply its coefficient");

    const float expected[] = {0.125f, -0.1f, 0.4f, 0.15f};
    float bypass[sizeof(expected) / sizeof(*expected)];
    memcpy(bypass, expected, sizeof(expected));
    render_playback(bypass, 2, 1, rate, (struct playback_options){ .bypass = 1 });
    require(memcmp(bypass, expected, sizeof(expected)) == 0, "Play32 bypass changed samples");
}

static void test_delay(float rate)
{
    const dfx_dsp_word memory_words = DSPS_SOFT_MEM_DELAY_LENGTH;
    float* memory = calloc((size_t)memory_words, sizeof(*memory));
    float parameters[DSPS_MAX_NUM_PARAMS] = {0};
    float* COMM_MEM_OFFSET = parameters;
    _Alignas(void*) float state[DSPS_NUM_STATE_VARS] = {0};
    struct hardwareMeterValType meters = {0};
    require(memory != NULL, "Could not allocate delay memory");
    require(dspsDly8Init(parameters, memory, memory_words, state,
                         DSPS_INIT_PARAMS | DSPS_INIT_MEMORY, rate) == OKAY,
            "Delay failed to initialize");

    const dfx_dsp_word stereo = 1;
    const dfx_dsp_word left_delay = 2;
    const dfx_dsp_word right_delay = 3;
    memcpy(DSP_STEREO_IN_FLAG, &stereo, sizeof(stereo));
    memcpy(ELEM0_DELAY, &left_delay, sizeof(left_delay));
    memcpy(ELEM1_DELAY, &right_delay, sizeof(right_delay));
    *(ELEM0_GAIN) = *(ELEM1_GAIN) = 1.0f;
    *(ELEM0_PAN_GAIN_LEFT) = *(ELEM1_PAN_GAIN_RIGHT) = 1.0f;
    *(DSP_MUTE_IN_FLAG) = *(WET_GAIN) = 1.0f;

    float samples[5 * channels] = {0.25f, -0.125f};
    dspsDly8Process32((dfx_dsp_word*)samples, 5, parameters, memory, state, &meters, 0);
    require(samples[2 * channels] == 0.25f && samples[3 * channels + 1] == -0.125f,
            "The delay taps did not preserve their configured offsets");
    free(memory);
}

static void test_noise_arithmetic(void)
{
    dfx_dsp_uword seed = 1;
    const dfx_dsp_uword expected[] = {1564908154u, 850950079u, 3167247072u, 719515053u};
    float noise = 0.0f;
    for (size_t i = 0; i < sizeof(expected) / sizeof(*expected); ++i) {
        kerUniformWhiteNoise(seed, 1.0f, noise);
        require(seed == expected[i], "Dither recurrence did not wrap at 32 bits");
        require(fabsf(noise) <= 1.0f, "Dither converted the seed to an out-of-range amplitude");
    }
}

int main(void)
{
    test_aural(44100.0f);
    test_aural(48000.0f);
    test_widener(44100.0f);
    test_widener(48000.0f);
    test_playback(44100.0f);
    test_playback(48000.0f);
    test_delay(44100.0f);
    test_delay(48000.0f);
    test_noise_arithmetic();
    return EXIT_SUCCESS;
}
