// cgltf and stb_image, in a target of their own: built without our warning flags.

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#define STBI_NO_STDIO
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
