#version 450

// Входные атрибуты вершины
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;

// Входные текстурные координаты вершины
layout(location = 2) in vec2 inUV;

// Мировая позиция вершины для фрагментного шейдера
layout(location = 0) out vec3 fragWorldPosition;

// Нормаль в мировых координатах
layout(location = 1) out vec3 fragWorldNormal;

// Текстурные координаты для фрагментного шейдера
layout(location = 2) out vec2 fragUV;

// Положение вершины относительно солнца
layout(location = 3) out vec4 out_shadow_position;

// Положение вершины относительно прожектора
layout(location = 4) out vec4 out_spot_shadow_position;

// Общие данные сцены
layout(std140, set = 0, binding = 0)
uniform SceneUniforms {
    mat4 view_projection;

    // Матрица проекции солнца
    mat4 shadow_projection;

    // Матрица проекции прожектора
    mat4 spot_shadow_projection;

    vec3 camera_position;
    vec3 directional_light_direction;
    vec3 directional_light_color;
    vec3 ambient_light;
    uint point_light_count;
    uint spot_light_count;
} scene_uniforms;

// Данные модели (набор 1)
layout(std140, set = 1, binding = 0)
uniform ModelUniform {
    mat4 model;
    vec3 albedo;
    uint use_texture;
    vec3 specular;
    float alpha;
} model_uniforms;

void main() {
    // Переводим вершину из локальных координат в мировые
    vec4 worldPosition =
        model_uniforms.model * vec4(inPosition, 1.0);

    // Проецируем вершину относительно основной камеры
    gl_Position =
        scene_uniforms.view_projection * worldPosition;

    // Передаём мировую позицию во фрагментный шейдер
    fragWorldPosition = worldPosition.xyz;

    // Корректно преобразуем нормаль при неравномерном масштабировании
    fragWorldNormal =
        transpose(inverse(
            mat3(model_uniforms.model)
        )) * inNormal;

    // Передаём UV во фрагментный шейдер
    fragUV = inUV;

    // Проецируем вершину относительно солнца
    out_shadow_position =
        scene_uniforms.shadow_projection *
        worldPosition;

    // Проецируем вершину относительно прожектора
    out_spot_shadow_position =
        scene_uniforms.spot_shadow_projection *
        worldPosition;
}
