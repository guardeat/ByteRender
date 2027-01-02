// Smooth randomness in space, from 0 to 1.

float random_at(vec3 cell) {
    return fract(sin(dot(cell, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float noise(vec3 place) {
    const vec3 cell = floor(place);
    const vec3 f = smoothstep(0.0, 1.0, place - cell);
    const vec2 o = vec2(0.0, 1.0);
    const vec4 near = vec4(random_at(cell + o.xxx), random_at(cell + o.yxx), random_at(cell + o.xyx),
                           random_at(cell + o.yyx));
    const vec4 far = vec4(random_at(cell + o.xxy), random_at(cell + o.yxy), random_at(cell + o.xyy),
                          random_at(cell + o.yyy));
    const vec4 along_z = mix(near, far, f.z);
    const vec2 along_y = mix(along_z.xy, along_z.zw, f.y);
    return mix(along_y.x, along_y.y, f.x);
}

// Of several sizes at once.
float clouds(vec3 place) {
    return (noise(place) * 4.0 + noise(place * 2.1) * 2.0 + noise(place * 4.3)) / 7.0;
}
