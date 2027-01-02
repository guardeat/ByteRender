// One triangle that covers the picture. Returns the place of its corner `index`, from -1 to 1 within the picture.
vec2 fullscreen_corner(int index) {
    return vec2(float((index << 1) & 2), float(index & 2)) * 2.0 - 1.0;
}
