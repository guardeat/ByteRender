layout(push_constant) uniform PushConstants { // src/bloom.cpp
    vec2 pixel; // 1 / the size of the output
    vec2 texel; // 1 / the size of `coarse`
    uint coarse;
    uint fine;
    uint bilinear; // a sampler
    float amount;
    uint calms;
} pc;
