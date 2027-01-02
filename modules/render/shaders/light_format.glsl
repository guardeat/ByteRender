// Light is kept in 16 bit floats (k_light_format). What is larger than they can hold would become infinite, and then
// not a number, which blurs such as bloom spread over the picture.
const float k_max_light = 65504.0;

vec3 storable(vec3 light) {
    return min(light, vec3(k_max_light));
}
