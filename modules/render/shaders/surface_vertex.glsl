// What a surface works with that moves the vertices of its meshes (VERTEX_FUNCTION of bytee_render_add_surface() in
// CMake). Its file defines
//
//     void move_vertex(MeshVertex mesh, inout Vertex vertex)
//
// which is called for every vertex, for the picture and for shadows. `vertex` arrives where the object's transform puts
// it. However far it is moved, it ends up within the material's max_offset of there. Whoever bends a surface turns its
// normals, too.
#ifndef BYTEE_RENDER_SURFACE_VERTEX_GLSL
#define BYTEE_RENDER_SURFACE_VERTEX_GLSL

#include "bytee/bindless.glsl"
#include "scene.glsl"

struct MeshVertex {
    vec3 position; // in the mesh; of a skinned object, in its pose
    vec2 uv;
    vec3 object_position; // where the object is: tells it from others of the same mesh
    vec4 tint;            // the object's
    float time;           // Frame::time
    Material material;    // `parameters` are shared with make_surface()
};

struct Vertex { // in the world
    vec3 position;
    vec3 normal;
    vec4 tangent; // w: which way the bitangent goes
};

// `texture_index`: mesh.material's base_color_texture or another of its textures; at full size.
vec4 sample_texture(uint texture_index, vec2 uv) {
    return bytee_sample_2d_lod(texture_index, pc.view.material_sampler, uv, 0.0);
}

#endif
