#include <string.h>

#include "pc/gfx/gfx_cc.h"

void gfx_cc_get_features(struct ColorCombiner* combiner, struct CCFeatures* features) {
    memset(features, 0, sizeof(*features));
    const int command_count = combiner->cm.use_2cycle ? 16 : 8;
    for (int i = 0; i < command_count; ++i) {
        const uint8_t command = combiner->shader_commands[i];
        if (command >= SHADER_INPUT_1 && command <= SHADER_INPUT_8 && command > features->num_inputs) {
            features->num_inputs = command;
        }
        features->used_textures[0] |= command == SHADER_TEXEL0 || command == SHADER_TEXEL0A;
        features->used_textures[1] |= command == SHADER_TEXEL1 || command == SHADER_TEXEL1A;
        features->do_noise |= command == SHADER_NOISE;
    }
}
