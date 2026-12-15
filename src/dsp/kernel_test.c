#include "codedefs.h"
#include "pt_defs.h"
#include "c_dsps.h"
#include "c_aural.h"
#include "c_wid.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

enum { channels = 2, frames = 131 };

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

int main(void)
{
    test_aural(44100.0f);
    test_aural(48000.0f);
    test_widener(44100.0f);
    test_widener(48000.0f);
    return EXIT_SUCCESS;
}
