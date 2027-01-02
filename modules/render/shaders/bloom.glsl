layout(push_constant) uniform PushConstants { // src/bloom.cpp
    vec2 pixel; // 1 / the size of the output
    vec2 texel; // 1 / the size of `source`
    uint source; // what is halved, or blurred
    uint sharp;  // what the blurred light is mixed with
    uint bilinear; // a sampler
    float amount;
    uint calms;
} pc;
