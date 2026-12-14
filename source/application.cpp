#include "application.hpp"

#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>
#include <cstring>

#include <fstream>
#include <vector>
#include <iostream>

#include <cmath>

#include <array>
#include <cstddef>
#include <cstdint>

#include <lodepng.h>
#include <cstdlib>

namespace application {

    struct Vertex { // создаем собственный составной тип данных с названием
        float position[3]; // Координаты вершины X, Y, Z
        float normal[3];   // Компоненты нормали NX, NY, NZ
        float uv[2];       // Текстурные координаты U и V
    };

    constexpr Vertex vertices[] = { // значение можно вычислить во время компиляции; тип элементов массива; название массива; компилятор сам определит кол-во эл-ов
        // Ребро AB
        {{ 1.0f,  1.0f / 3.0f,  1.0f / 3.0f}}, // 32-битные числа с плавающей точкой
        {{ 1.0f, -1.0f / 3.0f, -1.0f / 3.0f}},

        // Ребро AC
        {{ 1.0f / 3.0f,  1.0f,  1.0f / 3.0f}},
        {{-1.0f / 3.0f,  1.0f, -1.0f / 3.0f}},

        // Ребро AD
        {{ 1.0f / 3.0f,  1.0f / 3.0f,  1.0f}},
        {{-1.0f / 3.0f, -1.0f / 3.0f,  1.0f}},

        // Ребро BC
        {{ 1.0f / 3.0f, -1.0f / 3.0f, -1.0f}},
        {{-1.0f / 3.0f,  1.0f / 3.0f, -1.0f}},

        // Ребро BD
        {{ 1.0f / 3.0f, -1.0f, -1.0f / 3.0f}},
        {{-1.0f / 3.0f, -1.0f,  1.0f / 3.0f}},

        // Ребро CD
        {{-1.0f,  1.0f / 3.0f, -1.0f / 3.0f}},
        {{-1.0f, -1.0f / 3.0f,  1.0f / 3.0f}},
    };

    constexpr unsigned int indices[] = {
        // 4 треугольные грани
        // Около A
        0, 2, 4,

        // Около B
        1, 8, 6,

        // Около C
        3, 7, 10,

        // Около D
        5, 11, 9,

        // Шестиугольник ABC
        0, 1, 6,
        0, 6, 7,
        0, 7, 3,
        0, 3, 2,

        // Шестиугольник ABD
        0, 4, 5,
        0, 5, 9,
        0, 9, 8,
        0, 8, 1,

        // Шестиугольник ACD
        2, 3, 10,
        2, 10, 11,
        2, 11, 5,
        2, 5, 4,

        // Шестиугольник BCD
        6, 8, 9,
        6, 9, 11,
        6, 11, 10,
        6, 10, 7
    };

    // Количество вершин после разворачивания треугольников
    constexpr std::size_t expanded_vertex_count =
        sizeof(indices) / sizeof(indices[0]);

    // Вершины с вычисленными нормалями и новые индексы
    std::array<Vertex, expanded_vertex_count> vertices_with_normals{};
    std::array<uint32_t, expanded_vertex_count> expanded_indices{};

    // Процедурная генерация нормалей для всех треугольников
    void generateVertexNormals() {
        for (std::size_t i = 0; i < expanded_vertex_count; i += 3) {
            const Vertex& a = vertices[indices[i]];
            const Vertex& b = vertices[indices[i + 1]];
            const Vertex& c = vertices[indices[i + 2]];

            // Строим два вектора вдоль сторон треугольника
            float ux = b.position[0] - a.position[0];
            float uy = b.position[1] - a.position[1];
            float uz = b.position[2] - a.position[2];

            float vx = c.position[0] - a.position[0];
            float vy = c.position[1] - a.position[1];
            float vz = c.position[2] - a.position[2];

            // Векторное произведение двух сторон даёт нормаль
            float nx = uy * vz - uz * vy;
            float ny = uz * vx - ux * vz;
            float nz = ux * vy - uy * vx;

            // Нормализуем вектор до единичной длины
            float length = std::sqrt(nx * nx + ny * ny + nz * nz);

            if (length < 0.000001f) {
                continue;
            }

            nx /= length;
            ny /= length;
            nz /= length;

            // Находим центр треугольника
            float cx = (a.position[0] + b.position[0] + c.position[0]) / 3.0f;
            float cy = (a.position[1] + b.position[1] + c.position[1]) / 3.0f;
            float cz = (a.position[2] + b.position[2] + c.position[2]) / 3.0f;

            // Направляем нормаль наружу от центра фигуры
            if (nx * cx + ny * cy + nz * cz < 0.0f) {
                nx = -nx;
                ny = -ny;
                nz = -nz;
            }

            // Каждая вершина треугольника получает его нормаль
            for (std::size_t j = 0; j < 3; ++j) {
                std::size_t index = i + j;

                vertices_with_normals[index] = vertices[indices[index]];

                vertices_with_normals[index].normal[0] = nx;
                vertices_with_normals[index].normal[1] = ny;
                vertices_with_normals[index].normal[2] = nz;

                // Вычисляем текстурные координаты вершины
                vertices_with_normals[index].uv[0] =
                    (vertices_with_normals[index].position[0] + 1.0f) / 2.0f;

                vertices_with_normals[index].uv[1] =
                    (1.0f - vertices_with_normals[index].position[1]) / 2.0f;

                expanded_indices[index] = static_cast<uint32_t>(index);
            }
        }
    }

    // Диапазон индексов отдельной геометрической фигуры
    struct MeshRange {
        uint32_t first_index;
        uint32_t index_count;
    };

    // Общие массивы вершин и индексов всех фигур
    std::vector<Vertex> scene_vertices;
    std::vector<uint32_t> scene_indices;

    // Геометрия объектов сцены
    MeshRange tetrahedron_mesh{};
    MeshRange box_mesh{};
    MeshRange nose_mesh{};
    MeshRange wheel_mesh{};

    // Добавляем треугольник в общие массивы геометрии
    void addTriangle(
        const std::array<float, 3>& a,
        const std::array<float, 3>& b,
        const std::array<float, 3>& c
    ) {
        // Первый вектор вдоль стороны треугольника
        float ux = b[0] - a[0];
        float uy = b[1] - a[1];
        float uz = b[2] - a[2];

        // Второй вектор вдоль стороны треугольника
        float vx = c[0] - a[0];
        float vy = c[1] - a[1];
        float vz = c[2] - a[2];

        // Вычисляем нормаль векторным произведением
        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;

        // Вычисляем длину нормали
        float length = std::sqrt(
            nx * nx + ny * ny + nz * nz
        );

        // Пропускаем вырожденные треугольники
        if (length < 0.000001f) {
            return;
        }

        // Нормализуем вектор нормали
        nx /= length;
        ny /= length;
        nz /= length;

        // Добавляем каждую вершину треугольника
        for (const auto& p : { a, b, c }) {

            // Индекс новой вершины
            scene_indices.push_back(
                static_cast<uint32_t>(scene_vertices.size())
            );

            // Координаты, нормаль и UV
            scene_vertices.push_back({
                {p[0], p[1], p[2]},
                {nx, ny, nz},
                {0.0f, 0.0f}
                });
        }
    }

    // Создаём параллелепипед или сужающуюся призму
    MeshRange createBox(float front_half_width) {

        // Запоминаем начало индексов фигуры
        const uint32_t first_index =
            static_cast<uint32_t>(scene_indices.size());

        // Восемь вершин фигуры
        const std::array<float, 3> p[] = {
            {-0.5f, -0.5f, -0.5f},
            { 0.5f, -0.5f, -0.5f},
            { 0.5f,  0.5f, -0.5f},
            {-0.5f,  0.5f, -0.5f},

            {-front_half_width, -0.5f, 0.5f},
            { front_half_width, -0.5f, 0.5f},
            { front_half_width,  0.5f, 0.5f},
            {-front_half_width,  0.5f, 0.5f}
        };

        // Шесть четырёхугольных граней
        const uint32_t faces[][4] = {
            {0, 3, 2, 1},
            {4, 5, 6, 7},
            {0, 4, 7, 3},
            {1, 2, 6, 5},
            {0, 1, 5, 4},
            {3, 7, 6, 2}
        };

        // Разбиваем каждую грань на два треугольника
        for (const auto& f : faces) {

            addTriangle(
                p[f[0]],
                p[f[1]],
                p[f[2]]
            );

            addTriangle(
                p[f[0]],
                p[f[2]],
                p[f[3]]
            );
        }

        // Возвращаем диапазон индексов фигуры
        return {
            first_index,
            static_cast<uint32_t>(scene_indices.size())
                - first_index
        };
    }

    // Создаём цилиндр с осью вдоль X
    MeshRange createWheel() {

        const uint32_t first_index =
            static_cast<uint32_t>(scene_indices.size());

        // Количество сегментов окружности
        constexpr int segments = 32;

        // Радиус цилиндра
        constexpr float radius = 0.5f;

        for (int i = 0; i < segments; ++i) {

            // Углы двух соседних точек окружности
            float a = 2.0f * 3.14159265f * i
                / segments;

            float b = 2.0f * 3.14159265f * (i + 1)
                / segments;

            // Координаты точек окружности
            float ya = radius * std::cos(a);
            float za = radius * std::sin(a);

            float yb = radius * std::cos(b);
            float zb = radius * std::sin(b);

            // Вершины левой стороны цилиндра
            const std::array<float, 3> l0{
                -0.5f, ya, za
            };

            const std::array<float, 3> l1{
                -0.5f, yb, zb
            };

            // Вершины правой стороны цилиндра
            const std::array<float, 3> r0{
                0.5f, ya, za
            };

            const std::array<float, 3> r1{
                0.5f, yb, zb
            };

            // Боковая поверхность цилиндра
            addTriangle(l0, l1, r1);
            addTriangle(l0, r1, r0);

            // Левая круглая грань
            addTriangle(
                { -0.5f, 0.0f, 0.0f },
                l1,
                l0
            );

            // Правая круглая грань
            addTriangle(
                { 0.5f, 0.0f, 0.0f },
                r0,
                r1
            );
        }

        return {
            first_index,
            static_cast<uint32_t>(scene_indices.size())
                - first_index
        };
    }

    // Генерируем геометрию всех типов объектов сцены
    void createSceneGeometry() {

        // Генерируем нормали исходного тетраэдра
        generateVertexNormals();

        // Переносим вершины тетраэдра в общий массив
        scene_vertices.assign(
            vertices_with_normals.begin(),
            vertices_with_normals.end()
        );

        // Переносим индексы тетраэдра
        scene_indices.assign(
            expanded_indices.begin(),
            expanded_indices.end()
        );

        // Сохраняем диапазон индексов тетраэдра
        tetrahedron_mesh = {
            0,
            static_cast<uint32_t>(scene_indices.size())
        };

        // Генерируем остальные фигуры
        box_mesh = createBox(0.5f);
        nose_mesh = createBox(0.2f);
        wheel_mesh = createWheel();
    }

    // Максимальное количество используемых текстур
    constexpr uint32_t TEXTURE_COUNT = 3;

    // Ресурсы одной текстуры
    struct TextureGpu {
        VkImage image = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        VmaAllocation allocation = nullptr;
        VkSampler sampler = VK_NULL_HANDLE;
    };

    // Массив текстур
    std::array<TextureGpu, TEXTURE_COUNT> textures{};

    // Наборы дескрипторов для разных материалов
    std::array<VkDescriptorSet, TEXTURE_COUNT> vk_model_texture_sets{};

    // Выбранная команда болида и механиков
    int selected_team = 0;

    // Основные цвета команд: Ferrari, Red Bull, McLaren
    constexpr float team_colors[3][3] = {
        {0.85f, 0.025f, 0.035f},
        {0.045f, 0.085f, 0.36f},
        {1.0f, 0.35f, 0.025f}
    };

	VkBuffer vk_vertex_buffer = VK_NULL_HANDLE; // создаём переменную типа VkBuffer с названием vk_vertex_buffer; пока буфер не создан, переменная не содержит действительного дескриптора буфера
	VmaAllocation vk_vertex_buffer_allocation = nullptr; // тип, предоставляемый библиотекой Vulkan Memory Allocator (позволяет управлять выделенной для него памятью); объект, через который VMA управляет выделенной памятью; пока никакая память не выделена
    VkBuffer vk_index_buffer = VK_NULL_HANDLE; // создаём переменную типа VkBuffer с названием vk_index_buffer, в которой будет храниться дескриптор нашего индексного буфера.
    VmaAllocation vk_index_buffer_allocation = nullptr;

    // Буфер общих данных сцены
    VkBuffer vk_scene_uniform_buffer = VK_NULL_HANDLE;
    VmaAllocation vk_scene_uniform_buffer_allocation = nullptr;

    // Буфер для массива точечных источников света
    VkBuffer vk_point_lights_buffer = VK_NULL_HANDLE;
    VmaAllocation vk_point_lights_buffer_allocation = nullptr;

    // Буфер массива прожекторных источников света
    VkBuffer vk_spot_lights_buffer = VK_NULL_HANDLE;
    VmaAllocation vk_spot_lights_buffer_allocation = nullptr;

    // Динамический Uniform Buffer моделей
    VkBuffer vk_buffer_model_uniforms = VK_NULL_HANDLE;
    VmaAllocation vk_buffer_model_uniforms_allocation = nullptr;
    uint8_t* vk_buffer_model_uniforms_memory = nullptr;
    VkDeviceSize vk_buffer_model_uniforms_sizeof = 0;

    // Максимальное количество моделей
    constexpr uint32_t MAX_MODELS = 1024;

    VkShaderModule vk_vertex_shader = VK_NULL_HANDLE;
    VkShaderModule vk_fragment_shader = VK_NULL_HANDLE;

    // Разрешение карты теней
    constexpr uint32_t shadow_map_size = 4096;

    // Ресурсы для генерации карты теней.
    struct ShadowResources {

        // Формат изображения глубины
        VkFormat depth_image_format = VK_FORMAT_UNDEFINED;

        // Изображение глубины и выделенная для него память
        VkImage depth_image = VK_NULL_HANDLE;
        VmaAllocation depth_image_allocation = nullptr;

        // Логическое представление изображения
        VkImageView depth_image_view = VK_NULL_HANDLE;

        // Uniform Buffer с матрицей проекции теней
        VkBuffer uniform_buffer = VK_NULL_HANDLE;
        VmaAllocation uniform_buffer_allocation = nullptr;

        // Указатель на доступную CPU память буфера
        void* uniform_buffer_memory = nullptr;

        // Набор дескрипторов для генерации теней
        VkDescriptorSet descriptor_set = VK_NULL_HANDLE;

        // Признак того, что карта теней уже была сгенерирована
        bool initialized = false;
    };

    // Ресурсы карты теней направленного света
    ShadowResources shadow{};

    // Ресурсы карты теней прожекторного света
    ShadowResources spot_shadow{};

    // Вершинный шейдер генерации теней
    VkShaderModule shadow_vertex_shader = VK_NULL_HANDLE;

    // Графический конвейер генерации теней
    VkPipeline shadow_pipeline = VK_NULL_HANDLE;

    // Сэмплер со сравнением глубины
    VkSampler shadow_sampler = VK_NULL_HANDLE;

    // Матрица проекции относительно источника света
    struct alignas(16) ShadowUniforms {
        float shadow_projection[16];
    };

    static_assert(sizeof(ShadowUniforms) == 64);

    // Половина размера области ортографической проекции солнца
    float shadow_ortho_size = 18.0f;

    // Параметры смещения глубины
    float shadow_depth_bias_constant = 1.25f;
    float shadow_depth_bias_slope = 1.0f;

    // Параметры смещения глубины для прожектора
    float spot_shadow_depth_bias_constant = 1.25f;
    float spot_shadow_depth_bias_slope = 1.0f;

    // Схемы наборов дескрипторов сцены и модели
    VkDescriptorSetLayout vk_scene_descriptor_set_layout = VK_NULL_HANDLE;
    VkDescriptorSetLayout vk_model_descriptor_set_layout = VK_NULL_HANDLE;

    // Общий пул для выделения наборов дескрипторов
    VkDescriptorPool vk_descriptor_pool = VK_NULL_HANDLE;

    // Наборы дескрипторов сцены и модели
    VkDescriptorSet vk_scene_descriptor_set = VK_NULL_HANDLE;
    VkDescriptorSet vk_model_descriptor_set = VK_NULL_HANDLE;

    VkPipelineLayout vk_pipeline_layout = VK_NULL_HANDLE; // объект, описывающий интерфейс передачи некоторых ресурсов и данных в шейдеры
    VkPipeline vk_pipeline = VK_NULL_HANDLE; //handle графического конвейера, содержащего настройки обработки и отрисовки


    // Общие данные сцены (descriptor set = 0)
    struct alignas(16) SceneUniforms {

        // Матрица проекции относительно камеры.
        float view_projection[16];

        // Матрица проекции относительно источника света.
        float shadow_projection[16];

        // Матрица проекции относительно прожектора.
        float spot_shadow_projection[16];

        // Положение камеры в мировых координатах
        alignas(16) float camera_position[3];

        // Направление направленного источника света
        alignas(16) float directional_light_direction[3];

        // Цвет и интенсивность направленного света
        alignas(16) float directional_light_color[3];

        // Фоновое освещение
        alignas(16) float ambient_light[3];

        // Количество точечных источников и прожекторов
        uint32_t point_light_count;
        uint32_t spot_light_count;
    };

    // Данные отдельной модели (descriptor set = 1)
    struct alignas(16) ModelUniform {
        // Матрица преобразования модели
        float model[16];

        // Основной цвет материала
        alignas(16) float albedo[3];

        // Необходимость применения текстуры
        uint32_t use_texture;

        // Цвет зеркального блика
        alignas(16) float specular[3];

        // Коэффициент блеска материала
        float alpha;
    };

    // Структура точечного источника для Storage Buffer
    struct alignas(16) PointLightGpu {
        alignas(16) float position[3];
        alignas(16) float color[3];
    };

    // Проверяем соответствие стандарту std430
    static_assert(sizeof(PointLightGpu) == 32);
    static_assert(offsetof(PointLightGpu, color) == 16);
    static_assert(offsetof(ModelUniform, use_texture) == 76);

    // Параметры источника, доступные пользователю
    struct PointLightSettings {
        float position[3];
        float color[3];
        float intensity;
    };

    // Максимальное число источников в выделенной памяти GPU
    constexpr uint32_t MAX_POINT_LIGHTS = 32;

    // Список активных точечных источников
    std::vector<PointLightSettings> point_lights = {};

    // Структура прожектора для передачи в Storage Buffer
    struct alignas(16) SpotLightGpu {
        alignas(16) float position[3];
        alignas(16) float color[3];
        alignas(16) float direction[3];
        float inner_angle;
        float outer_angle;
    };

    // Проверяем расположение полей согласно std430
    static_assert(sizeof(SpotLightGpu) == 64);
    static_assert(offsetof(SpotLightGpu, inner_angle) == 44);
    static_assert(offsetof(SpotLightGpu, outer_angle) == 48);

    // Параметры прожектора для управления через ImGui
    struct SpotLightSettings {
        float position[3];
        float color[3];
        float direction[3];
        float intensity;
        float inner_angle;
        float outer_angle;
    };

    // Максимальное количество прожекторов в буфере
    constexpr uint32_t MAX_SPOT_LIGHTS = 32;

    // Прожектор под навесом пит-бокса
    std::vector<SpotLightSettings> spot_lights = {
        {
            {0.0f, 3.8f, -2.4f},
            {1.0f, 1.0f, 0.95f},
            {0.0f, -1.0f, 0.6f},
            18.0f,
            30.0f,
            50.0f
        }
    };

    // Проверяем размеры структур для std140
    static_assert(sizeof(SceneUniforms) == 272);

    static_assert(
        offsetof(SceneUniforms, spot_shadow_projection) == 128
        );

    static_assert(
        offsetof(SceneUniforms, shadow_projection) == 64
        );

    static_assert(sizeof(ModelUniform) == 96);

    // Тип проекции камеры
    bool use_perspective = true;

    // Начальное положение камеры
    float camera_position[3] = { 2.8f, 5.2f, 14.0f };

    // Начальные углы поворота камеры
    float camera_rotation[3] = { -16.3f, 15.3f, 0.0f };

    // Угол обзора перспективной камеры
    float camera_fov = 48.0f;

    // Параметры направленного источника света
    float light_direction[3] = { -0.5f, -1.0f, -0.5f };
    float light_color[3] = { 1.0f, 1.0f, 1.0f };
    float light_intensity = 1.0f;

    // Фоновое освещение
    float ambient_color[3] = { 0.15f, 0.15f, 0.15f };

    // Параметры зеркального отражения
    float material_specular[3] = { 0.25f, 0.25f, 0.25f };
    float material_alpha = 32.0f;

    // Дополнительное смещение механиков
    float mechanic_position[3] = { 0.0f, 0.0f, 0.0f };

    // Углы поворота механиков в градусах
    float mechanic_rotation[3] = { 0.0f, 0.0f, 0.0f };

    // Масштаб механиков
    float mechanic_scale = 1.0f;

    // Автоматическое вращение механиков
    bool mechanic_auto_rotation = false;

    // Параметры движения механиков
    bool animation_enabled = true;
    bool animation_paused = false;

    float animation_time = 0.0f;
    float animation_speed = 1.0f;

    // откуда брать данные вершин и как переходить от одной вершины к следующей
    constexpr VkVertexInputBindingDescription vertex_binding{ //структура Vulkan, описывающая источник вершинных данных
        .binding = 0, // задаём номер привязки источника вершинных данных
        .stride = sizeof(Vertex), // шаг; указываем, что следующая вершина начинается через 32 байт
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX, // данные переходят к следующей вершине при обработке очередной вершины
    };

    // какие именно данные находятся внутри одной вершины и как их интерпретировать
    // Описываем три атрибута каждой вершины
    constexpr VkVertexInputAttributeDescription vertex_attributes[] = {
        {
            .location = 0, // координаты позиции
            .binding = 0, // номер вершинного буфера
            .format = VK_FORMAT_R32G32B32_SFLOAT,
			.offset = offsetof(Vertex, position), // смещение в байтах от начала структуры Vertex до поля position
        },
        {
			.location = 1, // компоненты нормали
			.binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(Vertex, normal),
        },
        {
            .location = 2, // Текстурные координаты
            .binding = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(Vertex, uv),
        },
    };

    VkShaderModule loadShader(const char* filename) {
        auto& context = graphics::internal::context;


        // Открываем файл с бинарным кодом шейдера
        std::ifstream file(filename, std::ios::binary | std::ios::ate);

        if (!file) {
            std::cerr << "Cannot open shader: " << filename << '\n';
            return VK_NULL_HANDLE;
        }

        // Определяем размер файла в байтах
        const auto file_size = file.tellg();

        if (file_size <= 0 || file_size % 4 != 0) {
            std::cerr << "Invalid shader size: " << filename << '\n';
            return VK_NULL_HANDLE;
        }

        std::vector<uint32_t> code(
            static_cast<size_t>(file_size) / sizeof(uint32_t)
        );

        file.seekg(0);

        if (!file.read(
            reinterpret_cast<char*>(code.data()),
            static_cast<std::streamsize>(file_size)
        )) {
            std::cerr << "Cannot read shader: " << filename << '\n';
            return VK_NULL_HANDLE;
        }

        // Описываем создаваемый шейдерный модуль
        const VkShaderModuleCreateInfo shader_info{
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .codeSize = code.size() * sizeof(uint32_t),
            .pCode = code.data(),
        };

        VkShaderModule shader = VK_NULL_HANDLE;

		// Создаём объект Vulkan ShaderModule, который будет содержать скомпилированный шейдерный код
        if (vkCreateShaderModule(
            context.device,
            &shader_info,
            nullptr,
            &shader
        ) != VK_SUCCESS) {
            std::cerr << "Cannot create shader module\n";
            return VK_NULL_HANDLE;
        }

        return shader;
    }

    struct Mat4 {
        float data[16];
    };

    // Единичная матрица
    Mat4 identity() {
        Mat4 result{};

        result.data[0] = 1.0f;
        result.data[5] = 1.0f;
        result.data[10] = 1.0f;
        result.data[15] = 1.0f;

        return result;
    }

    // Умножение двух матриц
    Mat4 multiply(const Mat4& a, const Mat4& b) {
        Mat4 result{};

        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                for (int k = 0; k < 4; ++k) {
                    result.data[col * 4 + row] +=
                        a.data[k * 4 + row] *
                        b.data[col * 4 + k];
                }
            }
        }

        return result;
    }

    // Матрица перемещения
    Mat4 translation(float x, float y, float z) {
        Mat4 result = identity();

        result.data[12] = x;
        result.data[13] = y;
        result.data[14] = z;

        return result;
    }

    // Матрица поворота вокруг оси X
    Mat4 rotationX(float angle) {
        Mat4 result = identity();

        float c = std::cos(angle);
        float s = std::sin(angle);

        result.data[5] = c;
        result.data[6] = s;
        result.data[9] = -s;
        result.data[10] = c;

        return result;
    }

    // Матрица поворота вокруг оси Y
    Mat4 rotationY(float angle) {
        Mat4 result = identity();

        float c = std::cos(angle);
        float s = std::sin(angle);

        result.data[0] = c;
        result.data[2] = -s;
        result.data[8] = s;
        result.data[10] = c;

        return result;
    }

    // Матрица поворота вокруг оси Z
    Mat4 rotationZ(float angle) {
        Mat4 result = identity();

        float c = std::cos(angle);
        float s = std::sin(angle);

        result.data[0] = c;
        result.data[1] = s;
        result.data[4] = -s;
        result.data[5] = c;

        return result;
    }

    // Матрица масштабирования
    Mat4 scaling(float scale) {
        Mat4 result = identity();

        result.data[0] = scale;
        result.data[5] = scale;
        result.data[10] = scale;

        return result;
    }

    // Матрица перспективной проекции
    Mat4 perspective(float aspect, float fov_degrees) {
        Mat4 result{};

        // Переводим угол обзора из градусов в радианы
        const float fov = fov_degrees * 3.14159265f / 180.0f;

        const float nearPlane = 0.1f;
        const float farPlane = 100.0f;

        float f = 1.0f / std::tan(fov / 2.0f);

        result.data[0] = f / aspect;
        result.data[5] = -f;
        result.data[10] = farPlane / (nearPlane - farPlane);
        result.data[11] = -1.0f;
        result.data[14] =
            (farPlane * nearPlane) / (nearPlane - farPlane);

        return result;
    }

	// Матрица ортографической проекции
    Mat4 orthographic(float aspect) {
        Mat4 result{};

        const float halfHeight = 7.5f;
        const float halfWidth = halfHeight * aspect;

        const float nearPlane = 0.1f;
        const float farPlane = 100.0f;

        result.data[0] = 1.0f / halfWidth;
        result.data[5] = -1.0f / halfHeight;
        result.data[10] = 1.0f / (nearPlane - farPlane);
        result.data[14] = nearPlane / (nearPlane - farPlane);
        result.data[15] = 1.0f;

        return result;
    }

    // Тип трёхмерного вектора
    using Vec3 = std::array<float, 3>;

    // Вычитание трёхмерных векторов
    Vec3 subtract(const Vec3& a, const Vec3& b) {
        return {
            a[0] - b[0],
            a[1] - b[1],
            a[2] - b[2]
        };
    }

    // Скалярное произведение
    float dot(const Vec3& a, const Vec3& b) {
        return
            a[0] * b[0] +
            a[1] * b[1] +
            a[2] * b[2];
    }

    // Векторное произведение
    Vec3 cross(const Vec3& a, const Vec3& b) {
        return {
            a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]
        };
    }

    // Нормализация трёхмерного вектора
    Vec3 normalize(const Vec3& v) {

        const float length = std::sqrt(dot(v, v));

        // Исключаем деление на ноль
        if (length < 0.000001f) {
            return { 0.0f, 0.0f, 0.0f };
        }

        return {
            v[0] / length,
            v[1] / length,
            v[2] / length
        };
    }

    // Матрица вида камеры, направленной на заданную точку
    Mat4 lookAt(
        const Vec3& eye,
        const Vec3& target
    ) {
        // Направление взгляда камеры
        const Vec3 forward =
            normalize(subtract(target, eye));

        // Исходное направление вверх
        Vec3 up = { 0.0f, 1.0f, 0.0f };

        // Если направление взгляда почти вертикальное,
        // выбираем другой вспомогательный вектор
        if (std::abs(dot(forward, up)) > 0.999f) {
            up = { 0.0f, 0.0f, 1.0f };
        }

        // Направление вправо
        const Vec3 right =
            normalize(cross(forward, up));

        // Уточнённое направление вверх
        const Vec3 camera_up =
            cross(right, forward);

        // Формируем матрицу вида
        Mat4 result = identity();

        result.data[0] = right[0];
        result.data[4] = right[1];
        result.data[8] = right[2];

        result.data[1] = camera_up[0];
        result.data[5] = camera_up[1];
        result.data[9] = camera_up[2];

        result.data[2] = -forward[0];
        result.data[6] = -forward[1];
        result.data[10] = -forward[2];

        // Учитываем положение камеры
        result.data[12] = -dot(right, eye);
        result.data[13] = -dot(camera_up, eye);
        result.data[14] = dot(forward, eye);

        return result;
    }

    // Ортографическая матрица для направленного света
    Mat4 shadowOrthographic(float half_size) {

        Mat4 result{};

        // Границы объёма проекции по глубине
        const float nearPlane = 0.0f;
        const float farPlane = 80.0f;

        // Карта теней квадратная, поэтому размеры
        // области по X и Y одинаковы
        result.data[0] = 1.0f / half_size;

        // Инвертируем ось Y для Vulkan
        result.data[5] = -1.0f / half_size;

        // Преобразуем глубину в диапазон от 0 до 1
        result.data[10] =
            1.0f / (nearPlane - farPlane);

        result.data[14] =
            nearPlane / (nearPlane - farPlane);

        result.data[15] = 1.0f;

        return result;
    }

    // Формируем матрицу проекции направленного света
    Mat4 calculateShadowMatrix() {

        // Нормализуем направление распространения света
        Vec3 direction = normalize({
            light_direction[0],
            light_direction[1],
            light_direction[2]
            });

        // Обрабатываем нулевое направление света
        if (dot(direction, direction) < 0.000001f) {
            direction = { 0.0f, -1.0f, 0.0f };
        }

        // Центр области теней следует за камерой.
        const Vec3 target = {
            camera_position[0],
            camera_position[1],
            camera_position[2]
        };

        // Удаляем виртуальную камеру в сторону солнца.
        constexpr float light_distance = 40.0f;

        const Vec3 light_position = {
            target[0] - direction[0] * light_distance,
            target[1] - direction[1] * light_distance,
            target[2] - direction[2] * light_distance
        };

        // Матрица вида со стороны источника света.
        const Mat4 light_view =
            lookAt(light_position, target);

        // Ортографическая проекция источника света.
        const Mat4 light_projection =
            shadowOrthographic(shadow_ortho_size);

        // Формируем итоговую матрицу проекции теней.
        return multiply(light_projection, light_view);
    }

    // Формируем матрицу проекции прожекторного источника
    Mat4 calculateSpotShadowMatrix(bool& valid) {

        valid = false;

        // Если прожекторов нет, возвращаем единичную матрицу
        if (spot_lights.empty()) {
            return identity();
        }

        // Используем первый прожектор сцены
        const SpotLightSettings& spot = spot_lights[0];

        // Положение прожектора в мировом пространстве
        const Vec3 light_position = {
            spot.position[0],
            spot.position[1],
            spot.position[2]
        };

        // Исходное направление прожектора
        const Vec3 raw_direction = {
            spot.direction[0],
            spot.direction[1],
            spot.direction[2]
        };

        // Проверяем корректность направления
        if (dot(raw_direction, raw_direction) < 0.00000001f) {
            return identity();
        }

        // Нормализуем направление прожектора
        const Vec3 direction = normalize(raw_direction);

        // Определяем точку, на которую направлен прожектор
        const Vec3 target = {
            light_position[0] + direction[0],
            light_position[1] + direction[1],
            light_position[2] + direction[2]
        };

        // Формируем матрицу вида со стороны прожектора
        const Mat4 light_view =
            lookAt(light_position, target);

        // Полный угол обзора равен удвоенному внешнему углу
        const float fov = spot.outer_angle * 2.0f;

        // Используем перспективную проекцию
        const Mat4 light_projection =
            perspective(1.0f, fov);

        valid = true;

        // Формируем итоговую матрицу проекции теней
        return multiply(light_projection, light_view);
    }

	// Данные отдельного объекта сцены (хранение объектов)
    struct SceneObject {
        MeshRange mesh;
        Mat4 model;
        std::array<float, 3> color;
        bool use_texture;
    };

    // Список всех объектов сцены
    std::vector<SceneObject> scene_objects;

    // Неравномерное масштабирование по трём осям
    Mat4 scaling(float x, float y, float z) {
        Mat4 result = identity();

        result.data[0] = x;
        result.data[5] = y;
        result.data[10] = z;

        return result;
    }

    // Добавляем объект с собственным положением,
    // размерами и материалом
    void addObject(
        MeshRange mesh,
        float x, float y, float z,
        float sx, float sy, float sz,
        std::array<float, 3> color,
        bool textured = false
    ) { // Рассчитываем матрицу модели
        const Mat4 model = multiply(
            translation(x, y, z),
            scaling(sx, sy, sz)
        );

        // Добавляем объект в массив
        scene_objects.push_back({
            mesh,
            model,
            color,
            textured
            });
    }

    // Формируем список всех объектов сцены
    void updateSceneObjects() {

        scene_objects.clear();

        // Цвет выбранной команды
        const auto& c = team_colors[selected_team];

        const std::array<float, 3> team{
            c[0], c[1], c[2]
        };

        // Цвета остальных материалов
        const std::array<float, 3> dark{
            0.055f, 0.055f, 0.065f
        };

        const std::array<float, 3> metal{
            0.40f, 0.42f, 0.45f
        };

        const std::array<float, 3> red{
            0.75f, 0.04f, 0.03f
        };

        const std::array<float, 3> white{
            0.85f, 0.85f, 0.85f
        };

        const std::array<float, 3> yellow{
            0.95f, 0.75f, 0.08f
        };

        // Окружение пит-бокса

        // Пол
        addObject(
            box_mesh,
            0.0f, -0.10f, 0.0f,
            14.0f, 0.2f, 12.0f,
            { 0.38f, 0.39f, 0.41f }
        );

        // Задняя стенка
        addObject(
            box_mesh,
            0.0f, 2.1f, -5.7f,
            14.0f, 4.2f, 0.2f,
            metal
        );

        // Навес
        addObject(
            box_mesh,
            0.0f, 4.25f, -4.0f,
            14.0f, 0.25f, 3.6f,
            metal
        );

        // Опоры навеса и боковые ограждения
        for (float x : {-6.5f, 6.5f}) {

            // Опора навеса
            addObject(
                box_mesh,
                x, 2.1f, -2.3f,
                0.25f, 4.2f, 0.25f,
                metal
            );

            // Красно-белые секции ограждений
            for (int i = 0; i < 6; ++i) {
                addObject(
                    box_mesh,
                    x, 0.35f, -1.3f + i * 1.1f,
                    0.40f, 0.70f, 1.08f,
                    i % 2 ? white : red
                );
            }
        }

        // Продольная разметка рабочей зоны
        for (float x : {-4.1f, 4.1f}) {
            addObject(
                box_mesh,
                x, 0.015f, 0.0f,
                0.08f, 0.025f, 6.6f,
                yellow
            );
        }

        // Поперечная разметка рабочей зоны
        for (float z : {-3.3f, 3.3f}) {
            addObject(
                box_mesh,
                0.0f, 0.015f, z,
                8.2f, 0.025f, 0.08f,
                yellow
            );
        }

        // Болид Формулы-1

        // Основной корпус
        addObject(
            box_mesh,
            0.0f, 0.48f, -0.35f,
            1.02f, 0.48f, 3.1f,
            team
        );

        // Сужающийся нос болида
        addObject(
            nose_mesh,
            0.0f, 0.41f, 1.55f,
            0.90f, 0.30f, 1.55f,
            team
        );

        // Боковые понтоны
        for (float x : {-0.65f, 0.65f}) {
            addObject(
                box_mesh,
                x, 0.47f, -0.35f,
                0.50f, 0.36f, 1.65f,
                team
            );
        }

        // Кокпит пилота
        addObject(
            box_mesh,
            0.0f, 0.77f, -0.35f,
            0.56f, 0.15f, 0.90f,
            dark
        );

        // Воздухозаборник позади кокпита
        addObject(
            box_mesh,
            0.0f, 0.93f, -0.98f,
            0.42f, 0.50f, 0.45f,
            team
        );

        // Переднее антикрыло
        addObject(
            box_mesh,
            0.0f, 0.25f, 2.27f,
            2.50f, 0.14f, 0.40f,
            team
        );

        // Заднее антикрыло
        addObject(
            box_mesh,
            0.0f, 1.03f, -2.03f,
            2.40f, 0.15f, 0.40f,
            team
        );

        // Крепления заднего антикрыла
        for (float x : {-0.4f, 0.4f}) {
            addObject(
                box_mesh,
                x, 0.73f, -2.03f,
                0.12f, 0.60f, 0.25f,
                dark
            );
        }

        // Передняя и задняя пары колёс
        for (float z : {-1.45f, 1.45f}) {

            // Ось колёс
            addObject(
                box_mesh,
                0.0f, 0.52f, z,
                2.0f, 0.12f, 0.16f,
                dark
            );

            for (float x : {-1.02f, 1.02f}) {

                // Шина
                addObject(
                    wheel_mesh,
                    x, 0.52f, z,
                    0.50f, 1.04f, 1.04f,
                    dark
                );

                // Колёсный диск
                addObject(
                    wheel_mesh,
                    x + (x < 0 ? -0.26f : 0.26f),
                    0.52f, z,
                    0.05f, 0.56f, 0.56f,
                    metal
                );
            }
        }

        // Механики

        for (int i = 0; i < 4; ++i) {

            // Выбираем сторону болида
            const float side =
                i % 2 ? 1.0f : -1.0f;

            // Выбираем переднее или заднее колесо
            const float z =
                i < 2 ? 1.45f : -1.45f;

            // Индивидуальный сдвиг времени
            const float t =
                animation_time + i * 0.25f;

            // Коэффициент приближения к колесу
            const float progress = animation_enabled
                ? 0.5f - 0.5f * std::cos(t * 1.5f)
                : 0.0f;

            // Перемещение между дальней и ближней точками
            const float x = side *
                (3.4f + (1.90f - 3.4f) * progress);

            // Рассчитываем размер механика
            const float scale = 0.38f * mechanic_scale;

            // Переводим градусы в радианы
            constexpr float degToRad =
                3.14159265f / 180.0f;

            // Вычисляем углы поворота
            const float angleX =
                mechanic_rotation[0] * degToRad;

            const float angleY =
                mechanic_rotation[1] * degToRad +
                (mechanic_auto_rotation ? animation_time : 0.0f);

            const float angleZ =
                mechanic_rotation[2] * degToRad;

            // Формируем общую матрицу вращения
            const Mat4 rotation = multiply(
                rotationZ(angleZ),
                multiply(
                    rotationY(angleY),
                    rotationX(angleX)
                )
            );

            // Формируем матрицу преобразования модели
            const Mat4 model = multiply(
                translation(
                    x + mechanic_position[0],
                    scale + mechanic_position[1],
                    z + mechanic_position[2]
                ),
                multiply(
                    rotation,
                    scaling(scale)
                )
            );

            // Добавляем механика в список объектов сцены
            scene_objects.push_back({
                tetrahedron_mesh,
                model,
                {1.0f, 1.0f, 1.0f},
                true
                });
        }
    }

    // Создаём ресурсы карты теней указанного источника света
    bool createShadowResources(
        ShadowResources& shadow_map,
        uint32_t sampler_binding
    ) {

        auto& context = graphics::internal::context;

        // Выбор формата изображения глубины.

        const VkFormat candidates[] = {
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D16_UNORM,
        };

        for (const auto& format : candidates) {

            VkFormatProperties3 properties3{
                .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3,
            };

            VkFormatProperties2 properties{
                .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2,
                .pNext = &properties3,
            };

            // Получаем поддерживаемые возможности формата.
            vkGetPhysicalDeviceFormatProperties2(
                context.physical_device,
                format,
                &properties
            );

            // Формат должен поддерживать запись глубины,
            // сэмплирование и сравнение глубины.
            const VkFormatFeatureFlags2 required_features =
                VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT |
                VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT |
                VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_DEPTH_COMPARISON_BIT;

            if ((properties3.optimalTilingFeatures &
                required_features) == required_features) {

                shadow_map.depth_image_format = format;
                break;
            }
        }

        if (shadow_map.depth_image_format == VK_FORMAT_UNDEFINED) {
            std::cerr << "Failed to select shadow map format\n";
            return false;
        }

        // Создание изображения глубины

        const VkImageCreateInfo shadow_depth_info{
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,

            .imageType = VK_IMAGE_TYPE_2D,

            .format = shadow_map.depth_image_format,

            // Квадратная текстура размером 4096 x 4096
            .extent = {
                shadow_map_size,
                shadow_map_size,
                1
            },

            .mipLevels = 1,
            .arrayLayers = 1,

			.samples = VK_SAMPLE_COUNT_1_BIT, // Нет мультисэмплирования

            .tiling = VK_IMAGE_TILING_OPTIMAL,

            // Запись глубины и последующее чтение из шейдера.
            .usage =
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                VK_IMAGE_USAGE_SAMPLED_BIT,

            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,

            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };

        const VmaAllocationCreateInfo shadow_allocation_info{
            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        // Создаём изображение и выделяем для него память
        if (vmaCreateImage(
            context.allocator,
            &shadow_depth_info,
            &shadow_allocation_info,
            &shadow_map.depth_image,
            &shadow_map.depth_image_allocation,
            nullptr
        ) != VK_SUCCESS) {

            std::cerr << "Failed to create shadow depth image\n";
            return false;
        }

        // Создание представления изображения.

        const VkImageViewCreateInfo shadow_depth_view_info{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,

            .image = shadow_map.depth_image,

            .viewType = VK_IMAGE_VIEW_TYPE_2D,

            .format = shadow_map.depth_image_format,

            .subresourceRange = {
                // Используем только компонент глубины.
                .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,

                .baseMipLevel = 0,
                .levelCount = 1,

                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        };

        if (vkCreateImageView(
            context.device,
            &shadow_depth_view_info,
            nullptr,
            &shadow_map.depth_image_view
        ) != VK_SUCCESS) {

            std::cerr << "Failed to create shadow image view\n";
            return false;
        }

        // Создание специального сэмплера для текстуры глубины

        const VkSamplerCreateInfo shadow_sampler_info{
            .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,

            .magFilter = VK_FILTER_LINEAR,
            .minFilter = VK_FILTER_LINEAR,

            .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,

            // При выходе за пределы текстуры используем бортик
            .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
            .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
            .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,

            // Включаем автоматическое сравнение глубины
            .compareEnable = VK_TRUE,

            // Сравниваем глубину точки с глубиной в текстуре
            .compareOp = VK_COMPARE_OP_LESS,

            // Глубина за пределами текстуры равна единице (а белый, потому что белому цвету соответствует максимальная глубина — 1.0)
            // Мы условно считаем, что за пределами карты теней нет препятствий
            .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE,
        };

        // Создаём общий сэмплер только один раз
        if (shadow_sampler == VK_NULL_HANDLE) {

            if (vkCreateSampler(
                context.device,
                &shadow_sampler_info,
                nullptr,
                &shadow_sampler
            ) != VK_SUCCESS) {

                std::cerr << "Failed to create shadow sampler\n";
                return false;
            }
        }
        // Uniform Buffer матрицы проекции теней

        const VkBufferCreateInfo shadow_uniform_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,

            .size = sizeof(ShadowUniforms),

            .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,

            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        const VmaAllocationCreateInfo uniform_allocation_info{
            .flags =
                VMA_ALLOCATION_CREATE_MAPPED_BIT |
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,

            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        VmaAllocationInfo uniform_allocation_result{};

        // Создаём буфер с доступной CPU памятью
        if (vmaCreateBuffer(
            context.allocator,
            &shadow_uniform_info,
            &uniform_allocation_info,
            &shadow_map.uniform_buffer,
            &shadow_map.uniform_buffer_allocation,
            &uniform_allocation_result
        ) != VK_SUCCESS) {

            std::cerr << "Failed to create shadow uniform buffer\n";
            return false;
        }

        // Сохраняем адрес памяти для обновления матрицы
        shadow_map.uniform_buffer_memory =
            uniform_allocation_result.pMappedData;

        // Выделение набора дескрипторов

        const VkDescriptorSetAllocateInfo shadow_allocate_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,

            .descriptorPool = vk_descriptor_pool,

            .descriptorSetCount = 1,

            // Переиспользуем существующую схему сцены
            .pSetLayouts = &vk_scene_descriptor_set_layout,
        };

        if (vkAllocateDescriptorSets(
            context.device,
            &shadow_allocate_info,
            &shadow_map.descriptor_set
        ) != VK_SUCCESS) {

            std::cerr << "Failed to allocate shadow descriptor set\n";
            return false;
        }

        // Описываем Uniform Buffer карты теней
        const VkDescriptorBufferInfo shadow_buffer_descriptor{
            .buffer = shadow_map.uniform_buffer,

            .offset = 0,

            .range = sizeof(ShadowUniforms),
        };

        // Привязываем новый буфер вместо обычного буфера сцены
        const VkWriteDescriptorSet shadow_descriptor_write{
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

            .dstSet = shadow_map.descriptor_set,

            .dstBinding = 0,

            .descriptorCount = 1,

            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,

            .pBufferInfo = &shadow_buffer_descriptor,
        };

        vkUpdateDescriptorSets(
            context.device,
            1,
            &shadow_descriptor_write,
            0,
            nullptr
        );

        // Описываем текстуру карты теней и её сэмплер
        const VkDescriptorImageInfo shadow_image_descriptor{
            .sampler = shadow_sampler,

            .imageView = shadow_map.depth_image_view,

            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        };

        // Привязываем карту теней к нужному дескриптору сцены
        const VkWriteDescriptorSet shadow_image_write{
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

            .dstSet = vk_scene_descriptor_set,

            .dstBinding = sampler_binding,

            .descriptorCount = 1,

            .descriptorType =
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,

            .pImageInfo = &shadow_image_descriptor,
        };

        // Обновляем дескриптор карты теней
        vkUpdateDescriptorSets(
            context.device,
            1,
            &shadow_image_write,
            0,
            nullptr
        );

        return true;
    }

    bool createGraphicsPipeline() {
        auto& context = graphics::internal::context;

        // Указываем шейдеры графического конвейера
        const VkPipelineShaderStageCreateInfo shader_stages[] = {
            {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_VERTEX_BIT,
                .module = vk_vertex_shader,
                .pName = "main",
            },
            {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
                .module = vk_fragment_shader,
                .pName = "main",
            },
        };

        // Описываем расположение данных вершин
        const VkPipelineVertexInputStateCreateInfo vertex_input{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = 1,
            .pVertexBindingDescriptions = &vertex_binding,
            .vertexAttributeDescriptionCount = 3,
            .pVertexAttributeDescriptions = vertex_attributes,
        };

        // Указываем, что рисуем отдельные треугольники (примитивы)
        const VkPipelineInputAssemblyStateCreateInfo input_assembly{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        };

        // Настройки области вывода изображения
        const VkPipelineViewportStateCreateInfo viewport_state{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1,
            .scissorCount = 1,
        };

        // Настройки растеризации
        const VkPipelineRasterizationStateCreateInfo rasterization{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = VK_POLYGON_MODE_FILL,
            .cullMode = VK_CULL_MODE_NONE,
            .frontFace = VK_FRONT_FACE_CLOCKWISE,
            .lineWidth = 1.0f,
        };

        // Настройки мультисэмплинга
        const VkPipelineMultisampleStateCreateInfo multisampling{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        };

        // Проверка глубины
        const VkPipelineDepthStencilStateCreateInfo depth_stencil{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable = VK_TRUE,
            .depthWriteEnable = VK_TRUE,
            .depthCompareOp = VK_COMPARE_OP_LESS,
        };

        // Запись цвета в изображение
        const VkPipelineColorBlendAttachmentState color_attachment{
            .blendEnable = VK_FALSE,
            .colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT |
                VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT |
                VK_COLOR_COMPONENT_A_BIT,
        };

        const VkPipelineColorBlendStateCreateInfo color_blending{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = 1,
            .pAttachments = &color_attachment,
        };

        // Viewport и Scissor будем задавать при отрисовке
        const VkDynamicState dynamic_states[] = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR,
        };

        const VkPipelineDynamicStateCreateInfo dynamic_state{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .dynamicStateCount = 2,
            .pDynamicStates = dynamic_states,
        };

        // Схемы наборов дескрипторов для графического конвейера
        const VkDescriptorSetLayout descriptor_layouts[] = {
            vk_scene_descriptor_set_layout,
            vk_model_descriptor_set_layout,
        };

        // Описываем компоновку графического конвейера
        const VkPipelineLayoutCreateInfo pipeline_layout_info{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .setLayoutCount = 2,
            .pSetLayouts = descriptor_layouts,
        };

        if (vkCreatePipelineLayout(
            context.device,
            &pipeline_layout_info,
            nullptr,
            &vk_pipeline_layout
        ) != VK_SUCCESS) {
            return false;
        }

        // Собираем настройки графического конвейера
        const VkGraphicsPipelineCreateInfo pipeline_info{
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .stageCount = 2,
            .pStages = shader_stages,
            .pVertexInputState = &vertex_input,
            .pInputAssemblyState = &input_assembly,
            .pViewportState = &viewport_state,
            .pRasterizationState = &rasterization,
            .pMultisampleState = &multisampling,
            .pDepthStencilState = &depth_stencil,
            .pColorBlendState = &color_blending,
            .pDynamicState = &dynamic_state,
            .layout = vk_pipeline_layout,
            .renderPass = context.render_pass,
            .subpass = 0,
        };

        if (vkCreateGraphicsPipelines(
            context.device,
            VK_NULL_HANDLE,
            1,
            &pipeline_info,
            nullptr,
            &vk_pipeline
        ) != VK_SUCCESS) {
            vkDestroyPipelineLayout(
                context.device,
                vk_pipeline_layout,
                nullptr
            );
            vk_pipeline_layout = VK_NULL_HANDLE;
            return false;
        }

        return true;
    }

    // Создаём графический конвейер для генерации карты теней
    bool createShadowPipeline() {

        auto& context = graphics::internal::context;

        // Загружаем единственный вершинный шейдер
        shadow_vertex_shader =
            loadShader("shaders/shadowmapping.vert.spv");

        if (shadow_vertex_shader == VK_NULL_HANDLE) {
            return false;
        }

        // Описываем шейдерную стадию

        const VkPipelineShaderStageCreateInfo stage_infos[] = {
            {
                .sType =
                    VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,

                .stage = VK_SHADER_STAGE_VERTEX_BIT,

                .module = shadow_vertex_shader,

                .pName = "main",
            },
        };

        // Входные данные вершин

        // Используем только координаты вершины (нормали и текстурные координаты не нужны)
        const VkVertexInputAttributeDescription attributes[] = {
            {
                .location = 0,

                .binding = 0,

                .format = VK_FORMAT_R32G32B32_SFLOAT,

                .offset = offsetof(Vertex, position),
            },
        };

        const VkPipelineVertexInputStateCreateInfo input_state_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,

            .vertexBindingDescriptionCount = 1,

            .pVertexBindingDescriptions = &vertex_binding,

            .vertexAttributeDescriptionCount =
                sizeof(attributes) / sizeof(attributes[0]),

            .pVertexAttributeDescriptions = attributes,
        };

        // Сборка примитивов

        const VkPipelineInputAssemblyStateCreateInfo assembly_state_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,

            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        };

        // Область вывода

        const VkPipelineViewportStateCreateInfo viewport_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,

            .viewportCount = 1,

            .scissorCount = 1,
        };

        // Растеризация

        const VkPipelineRasterizationStateCreateInfo raster_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,

            .polygonMode = VK_POLYGON_MODE_FILL,

            .cullMode = VK_CULL_MODE_BACK_BIT,

            .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,

            // Включаем смещение при записи глубины
            .depthBiasEnable = VK_TRUE,

            .lineWidth = 1.0f,
        };

        // Мультисэмплирование

        const VkPipelineMultisampleStateCreateInfo sample_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,

            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        };

        // Тестирование и запись глубины

        const VkPipelineDepthStencilStateCreateInfo depth_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,

            // Включаем тестирование глубины
            .depthTestEnable = VK_TRUE,

            // Включаем запись глубины
            .depthWriteEnable = VK_TRUE,

            // Сохраняем ближайшие к источнику поверхности
            .depthCompareOp = VK_COMPARE_OP_LESS,
        };

        // Смешивание цветов

        const VkPipelineColorBlendStateCreateInfo blend_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,

            // Цветовые изображения не используются
            .attachmentCount = 0,

            .pAttachments = nullptr,
        };

        // Динамические параметры конвейера.

        const VkDynamicState dyn_states[] = {
            VK_DYNAMIC_STATE_VIEWPORT, // Область преобразования координат в изображение

            VK_DYNAMIC_STATE_SCISSOR, // Прямоугольная область, за пределами которой фрагменты отбрасываются

            // Позволяем изменять смещение глубины при отрисовке
            VK_DYNAMIC_STATE_DEPTH_BIAS,
        };

        const VkPipelineDynamicStateCreateInfo dyn_state_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,

            .dynamicStateCount =
                sizeof(dyn_states) / sizeof(dyn_states[0]),

            .pDynamicStates = dyn_states,
        };

        // Форматы изображений Dynamic Rendering.

        const VkPipelineRenderingCreateInfo format_info{
            .sType =
                VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,

            // Цветовые изображения отсутствуют
            .colorAttachmentCount = 0,

            // Используем только текстуру глубины
            .depthAttachmentFormat = shadow.depth_image_format,
        };

        // Создание графического конвейера(объединяем все описанные настройки в одну структуру

        const VkGraphicsPipelineCreateInfo info{
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,

            // Передаём информацию для динамического рендеринга
            .pNext = &format_info,

            .stageCount =
                sizeof(stage_infos) / sizeof(stage_infos[0]),

            .pStages = stage_infos,

            .pVertexInputState = &input_state_info,

            .pInputAssemblyState = &assembly_state_info,

            .pViewportState = &viewport_info,

            .pRasterizationState = &raster_info,

            .pMultisampleState = &sample_info,

            .pDepthStencilState = &depth_info,

            .pColorBlendState = &blend_info,

            .pDynamicState = &dyn_state_info,

            // Используем существующую компоновку конвейера
            .layout = vk_pipeline_layout,

            // Dynamic Rendering не требует объекта Render Pass
            .renderPass = VK_NULL_HANDLE,
        };

        if (vkCreateGraphicsPipelines(
            context.device,
            VK_NULL_HANDLE,
            1,
            &info,
            nullptr,
            &shadow_pipeline
        ) != VK_SUCCESS) {

            std::cerr << "Failed to create shadow pipeline\n";
            return false;
        }

        return true;
    }

	bool initialize() {
        auto& context = graphics::internal::context;

        /* Пути к изображениям (3 ЛР)
        const char* texture_paths[TEXTURE_COUNT] = {
            "textures/example.png",
            "textures/mountain.png",
            "textures/fire.png"
        };*/

        // Текстуры команд Формулы-1 (4 ЛР)
        const char* texture_paths[TEXTURE_COUNT] = {
            "textures/ferrari.png",
            "textures/redbull.png",
            "textures/mclaren.png"
        };

        // Общий staging-буфер для загрузки всех текстур
        VkBuffer vk_buffer_staging = VK_NULL_HANDLE;
        VmaAllocation vk_buffer_staging_allocation = nullptr;
        uint8_t* vk_buffer_staging_memory = nullptr;

        // Текущее смещение внутри общего staging-буфера
        VkDeviceSize vk_buffer_staging_offset = 0;

        // Размер общего staging-буфера: 128 МиБ
        const VkDeviceSize staging_buffer_size = 128 * 1024 * 1024;

        // Описываем staging-буфер
        const VkBufferCreateInfo staging_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = staging_buffer_size,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        // Параметры выделения памяти staging-буфера
        const VmaAllocationCreateInfo staging_buffer_allocation_info{
            .flags = VMA_ALLOCATION_CREATE_MAPPED_BIT |
                     VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        // Создаём буфер и выделяем память
        if (vmaCreateBuffer(
            context.allocator,
            &staging_buffer_info,
            &staging_buffer_allocation_info,
            &vk_buffer_staging,
            &vk_buffer_staging_allocation,
            nullptr
        ) != VK_SUCCESS) {
            std::cerr << "Failed to create and allocate Vulkan staging buffer\n";
            return false;
        }

        // Получаем указатель на память staging-буфера
        if (vmaMapMemory(
            context.allocator,
            vk_buffer_staging_allocation,
            (void**)&vk_buffer_staging_memory
        ) != VK_SUCCESS) {
            std::cerr << "Failed to map staging buffer memory\n";

            vmaDestroyBuffer(
                context.allocator,
                vk_buffer_staging,
                vk_buffer_staging_allocation
            );

            return false;
        }

        // Загружаем каждую текстуру
        for (uint32_t i = 0; i < TEXTURE_COUNT; ++i) {

            // Получаем ресурсы текущей текстуры
            TextureGpu& current_texture = textures[i];

            // Используем существующий код Vulkan для текущего изображения
            VkImage& vk_image = current_texture.image;
            VkImageView& vk_image_view = current_texture.view;
            VmaAllocation& vk_image_allocation = current_texture.allocation;
            VkSampler& vk_image_sampler = current_texture.sampler;

            // Размеры загружаемого изображения
            uint32_t width = 0;
            uint32_t height = 0;

            // Указатель на массив пикселей
            uint8_t* pixels = nullptr;

            // Загружаем и декодируем PNG в формат RGBA8
            if (lodepng_decode32_file(
                &pixels,
                &width,
                &height,
                texture_paths[i]
            ) != 0) {
                std::cerr << "Failed to decode PNG image file\n";
                return false;
            }

            // Проверяем результат загрузки
            std::cout << "Texture loaded: "
                << width << " x " << height << '\n';

            // Создаём двумерное изображение в формате RGBA8
            const VkImageCreateInfo image_info{
                .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                .imageType = VK_IMAGE_TYPE_2D,
                .format = VK_FORMAT_R8G8B8A8_UNORM,
                .extent = {
                    .width = width,
                    .height = height,
                    .depth = 1,
                },
                .mipLevels = 1,
                .arrayLayers = 1,
                .samples = VK_SAMPLE_COUNT_1_BIT,
                .tiling = VK_IMAGE_TILING_OPTIMAL, // Расположение в памяти должно быть оптимальным для GPU
                .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | // Изображение будет использоваться как цель для копирования
						 VK_IMAGE_USAGE_SAMPLED_BIT, // а затем как текстура для сэмплирования в шейдере
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, // Начальное состояние изображение на GPU

            };

            // Выделяем память для изображения на GPU
            const VmaAllocationCreateInfo image_allocation_info{
                .usage = VMA_MEMORY_USAGE_GPU_ONLY,
            };

            VmaAllocationInfo image_allocation_result{};

            if (vmaCreateImage(
                context.allocator,
                &image_info,
                &image_allocation_info,
                &vk_image,
                &vk_image_allocation,
                &image_allocation_result
            ) != VK_SUCCESS) {
                std::cerr << "Failed to create and allocate Vulkan image\n";
                return false;
            }

            // Создаём представление изображения
            const VkImageViewCreateInfo image_view_info{
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = vk_image, // для какого изображения создаётся представление
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = VK_FORMAT_R8G8B8A8_UNORM,
                .subresourceRange = { // Описывает диапазон подобластей изображения, к которым будет обращаться VkImageView
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0, // Индекс первого уровня MIP-уровня
					.levelCount = 1, // Количество MIP-уровней
                    .baseArrayLayer = 0, // Индекс начала слоя в массиве изображений
					.layerCount = 1, // Количество элементов в массиве изображений, которое может адресовать слайс
                },
            };

            if (vkCreateImageView(
                context.device,
                &image_view_info, // Адрес структуры с параметрами
                nullptr,
                &vk_image_view // Адрес переменной, куда записывается созданный дескриптор представления
            ) != VK_SUCCESS) {
                std::cerr << "Failed to create Vulkan image view\n";
                return false;
            }

            // Настраиваем сэмплирование текстуры
            const VkSamplerCreateInfo image_sampler_info{
                .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
				.magFilter = VK_FILTER_LINEAR, // Фильтрация при увеличении текстуры; интерполяция между соседними пикселями
				.minFilter = VK_FILTER_LINEAR, // Фильтрация при уменьшении текстуры
				.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST, // Режим фильтрации MIP-уровней; ближайший MIP-уровень
                .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            };

            if (vkCreateSampler(
                context.device,
                &image_sampler_info,
                nullptr,
                &vk_image_sampler
            ) != VK_SUCCESS) {
                std::cerr << "Failed to create Vulkan sampler\n";
                return false;
            }

            // Размер изображения в байтах: RGBA8 содержит 4 байта на пиксель
            const VkDeviceSize image_size =
                static_cast<VkDeviceSize>(width) * height * 4;

            // Смещение текущего изображения в общем staging-буфере
            VkDeviceSize vk_image_host_memory_offset;

            // Проверяем, помещается ли изображение в staging-буфер
            if (
                vk_buffer_staging_offset > staging_buffer_size ||
                image_size > image_allocation_result.size ||
                image_allocation_result.size >
                staging_buffer_size - vk_buffer_staging_offset
                ) {
                std::cerr << "Not enough staging buffer memory\n";
                std::free(pixels);
                return false;
            }

            // Запоминаем смещение текущего изображения
            vk_image_host_memory_offset = vk_buffer_staging_offset;

            // Копируем пиксели в staging-буфер с текущего смещения
            std::memcpy(
                vk_buffer_staging_memory + vk_buffer_staging_offset,
                pixels,
                image_size
            );

            // Сдвигаем указатель свободной области для следующей текстуры
            vk_buffer_staging_offset += image_allocation_result.size;

            // Делаем записанные данные доступными GPU
            vmaFlushAllocation(
                context.allocator,
                vk_buffer_staging_allocation,
                vk_image_host_memory_offset,
                image_size
            );

            // Исходный массив пикселей больше не нужен
            std::free(pixels);
            pixels = nullptr;

            // Создаём отдельный пул команд для однократного копирования
            const VkCommandPoolCreateInfo command_pool_info{
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
				.queueFamilyIndex = context.graphics_queue_index, // Индекс графической очереди, в которую будут отправляться команды
            };

            VkCommandPool vk_command_pool = VK_NULL_HANDLE;

            if (vkCreateCommandPool(
                context.device,
                &command_pool_info,
                nullptr,
                &vk_command_pool
            ) != VK_SUCCESS) {
                std::cerr << "Failed to create command pool\n";
                return false;
            }

            // Выделяем один командный буфер из пула
            const VkCommandBufferAllocateInfo command_buffer_info{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool = vk_command_pool, // Из какого пула создаем буфер команд
				.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, // Уровень командного буфера: главный/первичный
                .commandBufferCount = 1, // Выделить из пула кол-во буферов команд
            };

            VkCommandBuffer oneshot_command_buffer = VK_NULL_HANDLE;

            if (vkAllocateCommandBuffers(
                context.device,
                &command_buffer_info,
                &oneshot_command_buffer
            ) != VK_SUCCESS) {
                std::cerr << "Failed to allocate command buffer\n";
                return false;
            }

            // Командный буфер будет выполнен один раз
            const VkCommandBufferBeginInfo oneshot_begin{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, // Командный буфер будет выполнен один раз
            };

            if (vkBeginCommandBuffer(
                oneshot_command_buffer,
                &oneshot_begin
            ) != VK_SUCCESS) {
                std::cerr << "Failed to begin recording of a one-shot command buffer\n";
                return false;
            }

            // Переводим изображение в состояние для копирования
            const VkImageMemoryBarrier undef_to_transfer{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
				.srcAccessMask = 0, // До барьера доступ к памяти не требуется
				.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, // После барьера запись становится доступной
				.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, // Старое состояние изображения: неопределённое
				.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, // Переводим изображение в состояние для копирования
				.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, // Не передаем изображение между семействами очередей
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
				.image = vk_image, // Указываем, для какого изображения создаём барьер
				.subresourceRange = { // Описываем диапазон подобластей изображения, к которым будет применяться барьер
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            };

            // Устанавливаем барьер памяти в самом начале конвейера и ждем когда стадия копирования станет доступна
            vkCmdPipelineBarrier(
                oneshot_command_buffer,
                /* srcStageMask */ VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                /* dstStageMask */ VK_PIPELINE_STAGE_TRANSFER_BIT,
                /* dependencyFlags */ 0,
                /* VkMemoryBarrier[] */ 0, nullptr,
                /* VkBufferMemoryBarrier[] */ 0, nullptr,
                /* VkImageMemoryBarrier[] */ 1, &undef_to_transfer
            );

            // Описываем область копирования изображения
            const VkBufferImageCopy image_copy_region{
                .bufferOffset = vk_image_host_memory_offset, // смещение в байтах внутри staging-буфера
				.bufferRowLength = 0, // 0 означает, что строки пикселей идут подряд без пропусков
                .bufferImageHeight = 0,
				.imageSubresource = { // Какую часть изображения копируем
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = 0,
					.baseArrayLayer = 0, // Начальный слой в массиве изображений
                    .layerCount = 1,
                },
				.imageOffset = {0, 0, 0}, // Смещение в пикселях внутри изображения
                .imageExtent = {width, height, 1}, // Размер копируемой области
            };

            // Копируем пиксели из staging buffer в изображение GPU
            vkCmdCopyBufferToImage(
                oneshot_command_buffer, // Командный буфер, в который записываем команду для GPU
                vk_buffer_staging, // Откуда читаем пиксели
                vk_image, // Куда записываем пиксели
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, // Состояние изображения, подходящее для копирования в него
                1, // Количество описываемых областей копирования
                &image_copy_region // Адрес структуры с параметрами области копирования
            );

            // Переводим изображение из состояния для копирования в состояние для чтения из шейдера
            const VkImageMemoryBarrier transfer_to_sampled{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, // До барьера ждем запись в память изображения
                .dstAccessMask = VK_ACCESS_SHADER_READ_BIT, // После барьера чтение из шейдера
                .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, // Изображение подготовлено для получения данных при копировании
                .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, // Переводим изображение в состояние, предназначенное для чтения шейдером
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = vk_image,
                .subresourceRange = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            };

            // Устанавливаем барьер памяти для перевода изображения в состояние, подходящее для чтения шейдером
            // Сначала ждем завершение стадии копирования
            vkCmdPipelineBarrier(
                oneshot_command_buffer,
                /* srcStageMask */ VK_PIPELINE_STAGE_TRANSFER_BIT,
                /* dstStageMask */ VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                0,
                0, nullptr,
                0, nullptr,
                1, &transfer_to_sampled
            );

            // Завершаем запись команд
            if (vkEndCommandBuffer(oneshot_command_buffer) != VK_SUCCESS) {
                std::cerr << "Failed to end command buffer\n";
                return false;
            }

            // Далее отправляем GPU все подготовленные команды и ждём их выполнения
            // Создаём fence (барьер для CPU, а не для GPU) для ожидания завершения копирования
            // Сигнал, что GPU завершил отправленные команды
            VkFence oneshot_fence = VK_NULL_HANDLE;

            const VkFenceCreateInfo oneshot_fence_info{
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            };

            if (vkCreateFence(
                context.device,
                &oneshot_fence_info,
                nullptr,
                &oneshot_fence
            ) != VK_SUCCESS) {
                std::cerr << "Failed to create fence\n";
                return false;
            }

            // Отправляем командный буфер в графическую очередь GPU
            const VkSubmitInfo oneshot_submit_info{
                .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                .commandBufferCount = 1,
                .pCommandBuffers = &oneshot_command_buffer, // Передаём адрес командного буфера
            };

            // Отправляем команды GPU
            if (vkQueueSubmit(
                context.graphics_queue,
                1,
                &oneshot_submit_info,
                oneshot_fence
            ) != VK_SUCCESS) {
                std::cerr << "Failed to submit upload commands\n";
                return false;
            }

            // Ждём завершения всех команд копирования
            if (vkWaitForFences(
                context.device,
                1,
                &oneshot_fence,
                VK_TRUE, // Ждем пока выполнятся все команды
                UINT64_MAX // Ждем до "бесконечности"
            ) != VK_SUCCESS) {
                std::cerr << "Failed to wait for texture upload\n";
                return false;
            }

            // Уничтожаем временные ресурсы после завершения копирования
            vkDestroyFence(context.device, oneshot_fence, nullptr);
            vkDestroyCommandPool(context.device, vk_command_pool, nullptr);

            std::cout << "Texture uploaded to GPU\n";
        }

        // Все текстуры загружены, staging-буфер больше не нужен
        vmaUnmapMemory(
            context.allocator,
            vk_buffer_staging_allocation
        );

        // Освобождаем общий staging-буфер
        vmaDestroyBuffer(
            context.allocator,
            vk_buffer_staging,
            vk_buffer_staging_allocation
        );

        // Генерируем геометрию всех объектов сцены
        createSceneGeometry();

        // Размер общего массива вершин
        const std::size_t vertex_data_size =
            scene_vertices.size() * sizeof(Vertex);

        // Размер общего массива индексов
        const std::size_t index_data_size =
            scene_indices.size() * sizeof(uint32_t);

        // Создаём вершинный буфер в памяти GPU
        const VkBufferCreateInfo vertex_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = vertex_data_size,
            .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | // буфер используется для хранения вершин
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT, // GPU может копировать в него данные
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        // Память для вершин и индексов выделяем на GPU
        const VmaAllocationCreateInfo gpu_allocation_info{
            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        if (vmaCreateBuffer(
            context.allocator,
            &vertex_buffer_info,
            &gpu_allocation_info,
            &vk_vertex_buffer,
            &vk_vertex_buffer_allocation,
            nullptr
        ) != VK_SUCCESS) {
            std::cerr << "Failed to create GPU vertex buffer\n";
            return false;
        }

        // Создаём индексный буфер в памяти GPU
        const VkBufferCreateInfo index_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = index_data_size,
            .usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        if (vmaCreateBuffer(
            context.allocator,
            &index_buffer_info,
            &gpu_allocation_info,
            &vk_index_buffer,
            &vk_index_buffer_allocation,
            nullptr
        ) != VK_SUCCESS) {
            std::cerr << "Failed to create GPU index buffer\n";
            return false;
        }

        // Вычисляем смещения данных в промежуточном буфере
        const VkDeviceSize vertices_offset = 0;
        const VkDeviceSize indices_offset =
            (static_cast<VkDeviceSize>(vertex_data_size) + 3) &
            ~VkDeviceSize(3);

        const VkDeviceSize geometry_staging_size =
            indices_offset + index_data_size;

        // Создаём staging buffer для вершин и индексов
        VkBuffer geometry_staging_buffer = VK_NULL_HANDLE;
        VmaAllocation geometry_staging_allocation = nullptr;
        uint8_t* geometry_staging_memory = nullptr;

        const VkBufferCreateInfo geometry_staging_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = geometry_staging_size,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        const VmaAllocationCreateInfo geometry_staging_buffer_allocation_info{
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        if (vmaCreateBuffer(
            context.allocator,
            &geometry_staging_info,
            &geometry_staging_buffer_allocation_info,
            &geometry_staging_buffer,
            &geometry_staging_allocation,
            nullptr
        ) != VK_SUCCESS) {
            std::cerr << "Failed to create geometry staging buffer\n";
            return false;
        }

        // Получаем доступ к памяти staging buffer
        if (vmaMapMemory(
            context.allocator,
            geometry_staging_allocation,
            (void**)&geometry_staging_memory
        ) != VK_SUCCESS) {
            std::cerr << "Failed to map geometry staging buffer\n";
            return false;
        }

        std::memcpy(
            geometry_staging_memory + vertices_offset,
            scene_vertices.data(),
            vertex_data_size
        );

        std::memcpy(
            geometry_staging_memory + indices_offset,
            scene_indices.data(),
            index_data_size
        );

        // Обеспечиваем видимость записанных данных для GPU
        vmaFlushAllocation(
            context.allocator,
            geometry_staging_allocation,
            0,
            geometry_staging_size
        );

        // Создаём пул команд для переноса геометрии
        const VkCommandPoolCreateInfo geometry_pool_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex = context.graphics_queue_index,
        };

        VkCommandPool geometry_command_pool = VK_NULL_HANDLE;

        if (vkCreateCommandPool(
            context.device,
            &geometry_pool_info,
            nullptr,
            &geometry_command_pool
        ) != VK_SUCCESS) {
            std::cerr << "Failed to create geometry command pool\n";
            return false;
        }

        // Выделяем командный буфер
        const VkCommandBufferAllocateInfo geometry_command_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = geometry_command_pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };

        VkCommandBuffer geometry_command_buffer = VK_NULL_HANDLE;

        if (vkAllocateCommandBuffers(
            context.device,
            &geometry_command_info,
            &geometry_command_buffer
        ) != VK_SUCCESS) {
            std::cerr << "Failed to allocate geometry command buffer\n";
            return false;
        }

		// Начинаем запись однократных команд для копирования геометрии (вершин и индексов) в память GPU
        const VkCommandBufferBeginInfo geometry_begin{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        };

        if (vkBeginCommandBuffer(
            geometry_command_buffer,
            &geometry_begin
        ) != VK_SUCCESS) {
            std::cerr << "Failed to begin geometry upload\n";
            return false;
        }

        // Описываем копирование вершин
        const VkBufferCopy vertex_copy{
            .srcOffset = vertices_offset,
            .dstOffset = 0,
            .size = vertex_data_size,
        };

        vkCmdCopyBuffer(
			geometry_command_buffer, // Куда записываеи команду копирования
			geometry_staging_buffer, // Откуда копируем вершины: промежуточный буфер на CPU
			vk_vertex_buffer, // Куда копируем вершины: вершинный буфер на GPU
			1, // Кол-во областей копирования
			&vertex_copy // Адрес структуры с параметрами копирования
        );

        // Описываем копирование индексов
        const VkBufferCopy index_copy{
            .srcOffset = indices_offset,
            .dstOffset = 0,
            .size = index_data_size,
        };

        vkCmdCopyBuffer(
            geometry_command_buffer,
            geometry_staging_buffer,
            vk_index_buffer,
            1,
            &index_copy
        );

        // Делаем результаты копирования доступными для чтения вершин и индексов
        const VkMemoryBarrier geometry_barrier{
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT |
                             VK_ACCESS_INDEX_READ_BIT,
        };

        vkCmdPipelineBarrier(
            geometry_command_buffer,
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
            0,
            1, &geometry_barrier,
            0, nullptr,
            0, nullptr
        );

        // Завершаем запись команд
        if (vkEndCommandBuffer(geometry_command_buffer) != VK_SUCCESS) {
            std::cerr << "Failed to end geometry upload\n";
            return false;
        }

        // Создаём fence для ожидания GPU
        const VkFenceCreateInfo geometry_fence_info{
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        };

        VkFence geometry_fence = VK_NULL_HANDLE;

        if (vkCreateFence(
            context.device,
            &geometry_fence_info,
            nullptr,
            &geometry_fence
        ) != VK_SUCCESS) {
            return false;
        }

        // Отправляем команды в очередь GPU
        const VkSubmitInfo geometry_submit{
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .commandBufferCount = 1,
            .pCommandBuffers = &geometry_command_buffer,
        };

        if (vkQueueSubmit(
            context.graphics_queue,
            1,
            &geometry_submit,
            geometry_fence
        ) != VK_SUCCESS) {
            std::cerr << "Failed to submit geometry upload\n";
            return false;
        }

        // Ожидаем завершения копирования
        if (vkWaitForFences(
            context.device,
            1,
            &geometry_fence,
            VK_TRUE,
            UINT64_MAX
        ) != VK_SUCCESS) {
            return false;
        }

        // Уничтожаем временные ресурсы
        vkDestroyFence(context.device, geometry_fence, nullptr);
        vkDestroyCommandPool(context.device, geometry_command_pool, nullptr);

        vmaUnmapMemory(
            context.allocator,
            geometry_staging_allocation
        );

        vmaDestroyBuffer(
            context.allocator,
            geometry_staging_buffer,
            geometry_staging_allocation
        );

        // Общие параметры создания Uniform Buffer
        const VkBufferCreateInfo uniform_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = sizeof(SceneUniforms),
            .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        const VmaAllocationCreateInfo uniform_allocation_info{
            .flags = VMA_ALLOCATION_CREATE_MAPPED_BIT |
                     VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };

        // Описываем Uniform Buffer для общих данных сцены
        VkBufferCreateInfo scene_buffer_info = uniform_buffer_info;

        // Размер буфера равен размеру структуры SceneUniforms
        scene_buffer_info.size = sizeof(SceneUniforms);

        // Создаём буфер и выделяем память через VMA
        if (vmaCreateBuffer(
            context.allocator,
            &scene_buffer_info,
            &uniform_allocation_info,
            &vk_scene_uniform_buffer,
            &vk_scene_uniform_buffer_allocation,
            nullptr
        ) != VK_SUCCESS) {
            return false;
        }

        // Получаем свойства физического устройства
        VkPhysicalDeviceProperties physical_device_props{};

        vkGetPhysicalDeviceProperties(
            context.physical_device,
            &physical_device_props
        );

        // Определяем требуемое выравнивание динамического UBO
        const VkDeviceSize dynamic_buffer_alignment =
            physical_device_props.limits.minUniformBufferOffsetAlignment;

        // Вычисляем выровненный размер одной структуры
        vk_buffer_model_uniforms_sizeof =
            (sizeof(ModelUniform) + dynamic_buffer_alignment - 1) &
            ~(dynamic_buffer_alignment - 1);

        // Создаём один буфер для массива моделей
        VkBufferCreateInfo model_uniforms_buffer_info = uniform_buffer_info;

        model_uniforms_buffer_info.size =
            vk_buffer_model_uniforms_sizeof * MAX_MODELS;

        // Создаём буфер и выделяем память через VMA
        if (vmaCreateBuffer(
            context.allocator,
            &model_uniforms_buffer_info,
            &uniform_allocation_info,
            &vk_buffer_model_uniforms,
            &vk_buffer_model_uniforms_allocation,
            nullptr
        ) != VK_SUCCESS) {
            return false;
        }

        // Описываем Storage Buffer для точечных источников
        const VkBufferCreateInfo point_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = sizeof(PointLightGpu) * MAX_POINT_LIGHTS,
            .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        // Создаём буфер и выделяем доступную CPU память
        if (vmaCreateBuffer(
            context.allocator,
            &point_buffer_info,
            &uniform_allocation_info,
            &vk_point_lights_buffer,
            &vk_point_lights_buffer_allocation,
            nullptr
        ) != VK_SUCCESS) {
            return false;
        }

        // Описываем Storage Buffer для массива прожекторов
        const VkBufferCreateInfo spot_buffer_info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = sizeof(SpotLightGpu) * MAX_SPOT_LIGHTS,
            .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };

        // Создаём буфер и выделяем память через VMA
        if (vmaCreateBuffer(
            context.allocator,
            &spot_buffer_info,
            &uniform_allocation_info,
            &vk_spot_lights_buffer,
            &vk_spot_lights_buffer_allocation,
            nullptr
        ) != VK_SUCCESS) {
            return false;
        }

        // Привязка Uniform Buffer с общими данными сцены
        const VkDescriptorSetLayoutBinding scene_ubo_binding{
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT |
                          VK_SHADER_STAGE_FRAGMENT_BIT,
        };

        // Привязка Storage Buffer с точечными источниками
        const VkDescriptorSetLayoutBinding point_ssbo_binding{
            .binding = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        };

        // Привязка Storage Buffer с прожекторами
        const VkDescriptorSetLayoutBinding spot_ssbo_binding{
            .binding = 2,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        };

        // Привязка текстуры глубины с картой теней.
        const VkDescriptorSetLayoutBinding shadow_sampler_binding{
            .binding = 3,

            .descriptorType =
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,

            .descriptorCount = 1,

            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        };

        // Привязка карты теней прожекторного источника
        const VkDescriptorSetLayoutBinding spot_shadow_sampler_binding{
            .binding = 4,

            .descriptorType =
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,

            .descriptorCount = 1,

            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        };

        // Все привязки ресурсов сцены
        const VkDescriptorSetLayoutBinding scene_bindings[] = {
            scene_ubo_binding,
            point_ssbo_binding,
            spot_ssbo_binding,
            shadow_sampler_binding,
            spot_shadow_sampler_binding,
        };

        // Привязки ресурсов набора дескрипторов модели
        const VkDescriptorSetLayoutBinding model_bindings[] = {
            {
                // Динамический Uniform Buffer модели
                .binding = 0,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                .descriptorCount = 1,
                .stageFlags = VK_SHADER_STAGE_VERTEX_BIT |
                              VK_SHADER_STAGE_FRAGMENT_BIT,
            },
            {
                // Текстура и сэмплер модели
                .binding = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .descriptorCount = 1,
                .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            },
        };

        // Описываем схему набора дескрипторов сцены
        const VkDescriptorSetLayoutCreateInfo scene_layout_info{
            .sType =
                VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,

            .bindingCount =
                sizeof(scene_bindings) / sizeof(scene_bindings[0]),

            .pBindings = scene_bindings,
        };

        // Создаём схему набора дескрипторов сцены
        if (vkCreateDescriptorSetLayout(
            context.device,
            &scene_layout_info,
            nullptr,
            &vk_scene_descriptor_set_layout
        ) != VK_SUCCESS) {
            return false;
        }

        // Схема набора дескрипторов модели
        const VkDescriptorSetLayoutCreateInfo model_layout_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .bindingCount = 2,
            .pBindings = model_bindings,
        };

        // Создаём схему набора дескрипторов модели
        if (vkCreateDescriptorSetLayout(
            context.device,
            &model_layout_info,
            nullptr,
            &vk_model_descriptor_set_layout
        ) != VK_SUCCESS) {
            return false;
        }

        // Пул дескрипторов сцены, карт теней и материалов
        const VkDescriptorPoolSize descriptor_pool_sizes[] = {
            {
                // Основная сцена и две карты теней
                .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .descriptorCount = 3,
            },
            {
                // Динамические Uniform Buffer моделей
                .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                .descriptorCount = TEXTURE_COUNT,
            },
            {
                // По два Storage Buffer на каждый набор сцены
                .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                .descriptorCount = 6,
            },
            {
                // Текстуры материалов и карты теней
                .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .descriptorCount = TEXTURE_COUNT + 6,
            },
        };

        const VkDescriptorPoolCreateInfo pool_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,

            .maxSets = TEXTURE_COUNT + 3,

            .poolSizeCount =
                sizeof(descriptor_pool_sizes) /
                sizeof(descriptor_pool_sizes[0]),

            .pPoolSizes = descriptor_pool_sizes,
        };

        if (vkCreateDescriptorPool(
            context.device,
            &pool_info,
            nullptr,
            &vk_descriptor_pool
        ) != VK_SUCCESS) {
            return false;
        }

        // Массив схем в порядке номеров set
        const VkDescriptorSetLayout descriptor_layouts[] = {
            vk_scene_descriptor_set_layout,
            vk_model_descriptor_set_layout,
        };

        // Описываем выделение двух наборов дескрипторов
        const VkDescriptorSetAllocateInfo allocate_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = vk_descriptor_pool,
            .descriptorSetCount = 2,
            .pSetLayouts = descriptor_layouts,
        };

        VkDescriptorSet descriptor_sets[2]{};

        // Выделяем оба набора из общего пула
        if (vkAllocateDescriptorSets(
            context.device,
            &allocate_info,
            descriptor_sets
        ) != VK_SUCCESS) {
            return false;
        }

        // Сохраняем полученные наборы
        vk_scene_descriptor_set = descriptor_sets[0];
        vk_model_descriptor_set = descriptor_sets[1];

        // Первый материал использует уже выделенный набор
        vk_model_texture_sets[0] = vk_model_descriptor_set;

        // Схемы дополнительных наборов материалов
        std::array<VkDescriptorSetLayout, TEXTURE_COUNT - 1> extra_layouts{};
        extra_layouts.fill(vk_model_descriptor_set_layout);

        // Выделяем ещё два набора дескрипторов
        const VkDescriptorSetAllocateInfo extra_allocate_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = vk_descriptor_pool,
            .descriptorSetCount = TEXTURE_COUNT - 1,
            .pSetLayouts = extra_layouts.data(),
        };

        if (vkAllocateDescriptorSets(
            context.device,
            &extra_allocate_info,
            vk_model_texture_sets.data() + 1
        ) != VK_SUCCESS) {
            std::cerr << "Failed to allocate texture descriptor sets\n";
            return false;
        }

        // Дескриптор буфера общих данных сцены
        const VkDescriptorBufferInfo scene_buffer_descriptor{
            .buffer = vk_scene_uniform_buffer,
            .offset = 0,
            .range = sizeof(SceneUniforms),
        };

        // Новый Uniform Buffer модели
        const VkDescriptorBufferInfo model_buffer_descriptor{
            .buffer = vk_buffer_model_uniforms,
            .offset = 0,
            .range = sizeof(ModelUniform),
        };

        // Указываем Storage Buffer с массивом точечных источников
        const VkDescriptorBufferInfo point_buffer_descriptor{
            .buffer = vk_point_lights_buffer,
            .offset = 0,
            .range = sizeof(PointLightGpu) * MAX_POINT_LIGHTS,
        };

        // Информация о Storage Buffer с прожекторами
        const VkDescriptorBufferInfo spot_buffer_descriptor{
            .buffer = vk_spot_lights_buffer,
            .offset = 0,
            .range = sizeof(SpotLightGpu) * MAX_SPOT_LIGHTS,
        };

        // Изображение и сэмплер первого материала
        const VkDescriptorImageInfo image_descriptor{
            .sampler = textures[0].sampler,
            .imageView = textures[0].view,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        };

        vk_vertex_shader = loadShader("shaders/basic.vert.spv");
        vk_fragment_shader = loadShader("shaders/basic.frag.spv");

        if (vk_vertex_shader == VK_NULL_HANDLE ||
            vk_fragment_shader == VK_NULL_HANDLE) {
            std::cerr << "Failed to load shaders\n";
            return false;
        }

        // Записываем ссылки на буферы в два набора дескрипторов
        const VkWriteDescriptorSet descriptor_writes[] = {
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = vk_scene_descriptor_set,
                .dstBinding = 0,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .pBufferInfo = &scene_buffer_descriptor,
            },
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = vk_model_descriptor_set,
                .dstBinding = 0,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                .pBufferInfo = &model_buffer_descriptor,
            },
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = vk_scene_descriptor_set,
                .dstBinding = 1,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                .pBufferInfo = &point_buffer_descriptor,
            },
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = vk_scene_descriptor_set,
                .dstBinding = 2,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                .pBufferInfo = &spot_buffer_descriptor,
            },
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = vk_model_descriptor_set, // В какой набор дескрипторов
                .dstBinding = 1,
                .dstArrayElement = 0,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .pImageInfo = &image_descriptor,
            },
        };

        // Обновляем оба набора дескрипторов
        vkUpdateDescriptorSets(
            context.device,
            5,
            descriptor_writes,
            0,
            nullptr
        );

        // Заполняем наборы дескрипторов остальных материалов
        for (uint32_t i = 1; i < TEXTURE_COUNT; ++i) {

            const VkDescriptorImageInfo extra_image_info{
                .sampler = textures[i].sampler,
                .imageView = textures[i].view,
                .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            };

            const VkWriteDescriptorSet extra_writes[] = {
                {
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet = vk_model_texture_sets[i],
                    .dstBinding = 0,
                    .descriptorCount = 1,
                    .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                    .pBufferInfo = &model_buffer_descriptor,
                },
                {
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet = vk_model_texture_sets[i],
                    .dstBinding = 1,
                    .descriptorCount = 1,
                    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                    .pImageInfo = &extra_image_info,
                },
            };

            vkUpdateDescriptorSets(
                context.device,
                2,
                extra_writes,
                0,
                nullptr
            );
        }

        // Создаём основной графический конвейер
        if (!createGraphicsPipeline()) {
            std::cerr << "Failed to create graphics pipeline\n";
            return false;
        }

        // Создаём ресурсы карты теней солнца
        if (!createShadowResources(shadow, 3)) {
            std::cerr << "Failed to create sun shadow resources\n";
            return false;
        }

        // Создаём ресурсы карты теней прожектора
        if (!createShadowResources(spot_shadow, 4)) {
            std::cerr << "Failed to create spot shadow resources\n";
            return false;
        }

        // Создаём конвейер генерации теней
        if (!createShadowPipeline()) {
            std::cerr << "Failed to create shadow pipeline\n";
            return false;
        }

        return true;
	}

	void shutdown() { // функция освобождает все ресурсы, которые были созданы в initialize
		auto& context = graphics::internal::context;
		vkQueueWaitIdle(context.graphics_queue);

        // Уничтожаем общий графический конвейер генерации теней
        vkDestroyPipeline(
            context.device,
            shadow_pipeline,
            nullptr
        );

        // Уничтожаем вершинный шейдер генерации теней
        vkDestroyShaderModule(
            context.device,
            shadow_vertex_shader,
            nullptr
        );

        // Уничтожаем сэмплер карты теней
        vkDestroySampler(
            context.device,
            shadow_sampler,
            nullptr
        );

        // Уничтожаем представление изображения глубины
        vkDestroyImageView(
            context.device,
            shadow.depth_image_view,
            nullptr
        );

        // Уничтожаем изображение глубины и освобождаем память
        vmaDestroyImage(
            context.allocator,
            shadow.depth_image,
            shadow.depth_image_allocation
        );

        // Освобождаем Uniform Buffer матрицы проекции теней
        vmaDestroyBuffer(
            context.allocator,
            shadow.uniform_buffer,
            shadow.uniform_buffer_allocation
        );

        // Уничтожаем представление карты теней прожектора
        vkDestroyImageView(
            context.device,
            spot_shadow.depth_image_view,
            nullptr
        );

        // Уничтожаем изображение глубины прожектора
        vmaDestroyImage(
            context.allocator,
            spot_shadow.depth_image,
            spot_shadow.depth_image_allocation
        );

        // Освобождаем Uniform Buffer прожектора
        vmaDestroyBuffer(
            context.allocator,
            spot_shadow.uniform_buffer,
            spot_shadow.uniform_buffer_allocation
        );

        // Уничтожаем ресурсы всех загруженных текстур
        for (TextureGpu& texture : textures) {

            if (texture.sampler != VK_NULL_HANDLE) {
                vkDestroySampler(
                    context.device,
                    texture.sampler,
                    nullptr
                );
            }

            if (texture.view != VK_NULL_HANDLE) {
                vkDestroyImageView(
                    context.device,
                    texture.view,
                    nullptr
                );
            }

            if (texture.image != VK_NULL_HANDLE) {
                vmaDestroyImage(
                    context.allocator,
                    texture.image,
                    texture.allocation
                );
            }
        }

        vkDestroyPipeline(context.device, vk_pipeline, nullptr);

        vkDestroyPipelineLayout(context.device, vk_pipeline_layout, nullptr);

        vkDestroyDescriptorPool(
            context.device,
            vk_descriptor_pool,
            nullptr
        );

        // Уничтожаем схемы наборов дескрипторов
        vkDestroyDescriptorSetLayout(
            context.device,
            vk_scene_descriptor_set_layout,
            nullptr
        );

        vkDestroyDescriptorSetLayout(
            context.device,
            vk_model_descriptor_set_layout,
            nullptr
        );

        // Освобождаем буфер общих данных сцены
        vmaDestroyBuffer(
            context.allocator,
            vk_scene_uniform_buffer,
            vk_scene_uniform_buffer_allocation
        );

        // Освобождаем буфер данных модели
        vmaDestroyBuffer(
            context.allocator,
            vk_buffer_model_uniforms,
            vk_buffer_model_uniforms_allocation
        );

        // Освобождаем Storage Buffer точечных источников
        vmaDestroyBuffer(
            context.allocator,
            vk_point_lights_buffer,
            vk_point_lights_buffer_allocation
        );

        // Освобождаем Storage Buffer прожекторов
        vmaDestroyBuffer(
            context.allocator,
            vk_spot_lights_buffer,
            vk_spot_lights_buffer_allocation
        );

        vkDestroyShaderModule(context.device, vk_vertex_shader, nullptr);
        vkDestroyShaderModule(context.device, vk_fragment_shader, nullptr);

		vmaDestroyBuffer( // освобождаем память, выделенную для буфера вершин; функция освобождает память, выделенную для буфера вершин, и уничтожает сам буфер
            context.allocator,
            vk_vertex_buffer,
            vk_vertex_buffer_allocation
        );

		vmaDestroyBuffer( // освобождаем память, выделенную для буфера индексов; функция освобождает память, выделенную для буфера индексов, и уничтожает сам буфер
            context.allocator,
            vk_index_buffer,
            vk_index_buffer_allocation
        );
	}

	//void update([[maybe_unused]] double time) {
	//	ImGui::ShowDemoWindow();
	//}

    void update([[maybe_unused]] double time) {
        ImGui::SetNextWindowSize(
            ImVec2(400.0f, 620.0f),
            ImGuiCond_Once
        );

        ImGui::Begin("F1 Pit Stop");

        // Выбор типа проекции
        if (ImGui::Button("Orthographic")) {
            use_perspective = false;
        }

        ImGui::SameLine();

        if (ImGui::Button("Perspective")) {
            use_perspective = true;
        }

        // Показываем текущий режим проекции
        ImGui::Text(
            "Current projection: %s",
            use_perspective ? "Perspective" : "Orthographic"
        );

        ImGui::Separator();
        ImGui::Text("Camera");

        // Управление положением камеры
        ImGui::SliderFloat3(
            "Camera Position",
            camera_position,
            -20.0f,
            20.0f
        );

        // Управление углами поворота камеры
        ImGui::SliderFloat3(
            "Camera Rotation",
            camera_rotation,
            -180.0f,
            180.0f
        );

        // Управление углом обзора перспективной камеры
        ImGui::SliderFloat(
            "Camera FOV",
            &camera_fov,
            20.0f,
            110.0f
        );

        // Выбор команды
        ImGui::Separator();
        ImGui::Text("Team");

        const char* team_names[] = {
            "Ferrari",
            "Red Bull",
            "McLaren"
        };

        ImGui::Combo(
            "Team",
            &selected_team,
            team_names,
            3
        );

        // Управление преобразованиями механиков
        ImGui::Separator();
        ImGui::Text("Mechanics");

        // Дополнительное перемещение механиков
        ImGui::SliderFloat3(
            "Mechanics Position",
            mechanic_position,
            -2.0f,
            2.0f
        );

        // Вращение вокруг трёх осей
        ImGui::SliderFloat3(
            "Mechanics Rotation",
            mechanic_rotation,
            -180.0f,
            180.0f
        );

        // Изменение размера механиков
        ImGui::SliderFloat(
            "Mechanics Scale",
            &mechanic_scale,
            0.2f,
            2.0f
        );

        // Автоматическое вращение вокруг оси Y
        ImGui::Checkbox(
            "Auto Rotation",
            &mechanic_auto_rotation
        );

        // Сброс преобразований механиков
        if (ImGui::Button("Reset Mechanics")) {

            for (int i = 0; i < 3; ++i) {
                mechanic_position[i] = 0.0f;
                mechanic_rotation[i] = 0.0f;
            }

            mechanic_scale = 1.0f;
            mechanic_auto_rotation = false;
        }

        // Параметры материала
        ImGui::Separator();
        ImGui::Text("Material");

        ImGui::ColorEdit3(
            "Specular",
            material_specular
        );

        ImGui::SliderFloat(
            "Shininess",
            &material_alpha,
            1.0f,
            256.0f
        );

        // Параметры освещения сцены
        ImGui::Separator();
        ImGui::Text("Lighting");

        ImGui::SliderFloat3(
            "Light Direction",
            light_direction,
            -1.0f,
            1.0f
        );

        ImGui::ColorEdit3("Light Color", light_color);

        ImGui::SliderFloat(
            "Light Intensity",
            &light_intensity,
            0.0f,
            5.0f
        );

        ImGui::ColorEdit3("Ambient Light", ambient_color);

        // Настройки карты теней

        ImGui::Separator();
        ImGui::Text("Shadow Mapping");

        // Размер области ортографической проекции
        ImGui::SliderFloat(
            "Shadow Ortho Size",
            &shadow_ortho_size,
            2.0f,
            40.0f
        );

        // Постоянная составляющая смещения глубины
        ImGui::SliderFloat(
            "Depth Bias Constant",
            &shadow_depth_bias_constant,
            0.0f,
            10.0f
        );

        // Смещение, зависящее от наклона поверхности
        ImGui::SliderFloat(
            "Depth Bias Slope",
            &shadow_depth_bias_slope,
            0.0f,
            10.0f
        );

        // Восстанавливаем начальные настройки теней
        if (ImGui::Button("Reset Shadows")) {

            shadow_ortho_size = 18.0f;

            shadow_depth_bias_constant = 1.25f;

            shadow_depth_bias_slope = 1.0f;
        }

        // Настройки карты теней прожектора
        ImGui::Separator();
        ImGui::Text("Spot Light Shadows");

        if (!spot_lights.empty()) {
            ImGui::Text("Source: Spot Light 1");

            ImGui::SliderFloat(
                "Spot Bias Constant",
                &spot_shadow_depth_bias_constant,
                0.0f,
                10.0f
            );

            ImGui::SliderFloat(
                "Spot Bias Slope",
                &spot_shadow_depth_bias_slope,
                0.0f,
                10.0f
            );

            if (ImGui::Button("Reset Spot Shadows")) {
                spot_shadow_depth_bias_constant = 1.25f;
                spot_shadow_depth_bias_slope = 1.0f;
            }
        }

        ImGui::Separator();
        ImGui::Text("Point Lights");

        // Кнопка добавления нового точечного источника
        if (ImGui::Button("Add Point Light") &&
            point_lights.size() < MAX_POINT_LIGHTS) {

            point_lights.push_back({
                {2.0f, 1.5f, 2.0f},
                {1.0f, 1.0f, 1.0f},
                5.0f
                });
        }

        // Настройки каждого активного источника
        for (std::size_t i = 0; i < point_lights.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));

            ImGui::Text("Point Light %d", static_cast<int>(i + 1));

            // Положение источника
            ImGui::SliderFloat3(
                "Position",
                point_lights[i].position,
                -5.0f,
                5.0f
            );

            // Цвет источника
            ImGui::ColorEdit3("Color", point_lights[i].color);

            // Интенсивность источника
            ImGui::SliderFloat(
                "Intensity",
                &point_lights[i].intensity,
                0.0f,
                20.0f
            );

            // Удаление источника
            if (ImGui::Button("Remove")) {
                point_lights.erase(point_lights.begin() + i);
                ImGui::PopID();
                break;
            }

            ImGui::Separator();
            ImGui::PopID();
        }


        ImGui::Separator();
        ImGui::Text("Spot Lights");

        // Добавление нового прожектора
        if (ImGui::Button("Add Spot Light") &&
            spot_lights.size() < MAX_SPOT_LIGHTS) {

            spot_lights.push_back({
                    {0.0f, 3.8f, -2.4f},  // Положение
                    {1.0f, 1.0f, 1.0f},   // Цвет
                    {0.0f, -1.0f, 0.6f},  // Направление
                    18.0f,                // Интенсивность
                    30.0f,                // Внутренний угол
                    50.0f                 // Внешний угол
                });
        }

        // Отдельная область идентификаторов для прожекторов
        ImGui::PushID("SpotLights");

        // Настройка всех активных прожекторов
        for (std::size_t i = 0; i < spot_lights.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));

            ImGui::Text("Spot Light %d", static_cast<int>(i + 1));

            // Положение источника в пространстве
            ImGui::SliderFloat3(
                "Position",
                spot_lights[i].position,
                -5.0f,
                5.0f
            );

            // Направление светового конуса
            ImGui::SliderFloat3(
                "Direction",
                spot_lights[i].direction,
                -1.0f,
                1.0f
            );

            // Цвет и интенсивность источника
            ImGui::ColorEdit3("Color", spot_lights[i].color);

            ImGui::SliderFloat(
                "Intensity",
                &spot_lights[i].intensity,
                0.0f,
                20.0f
            );

            // Внутренний и внешний углы светового конуса
            ImGui::SliderFloat(
                "Inner Angle",
                &spot_lights[i].inner_angle,
                1.0f,
                89.0f
            );

            ImGui::SliderFloat(
                "Outer Angle",
                &spot_lights[i].outer_angle,
                1.0f,
                89.0f
            );

            // Внешний угол не должен быть меньше внутреннего
            if (spot_lights[i].outer_angle <
                spot_lights[i].inner_angle) {

                spot_lights[i].outer_angle =
                    spot_lights[i].inner_angle;
            }

            // Удаление прожектора
            if (ImGui::Button("Remove")) {
                spot_lights.erase(spot_lights.begin() + i);
                ImGui::PopID();
                break;
            }

            ImGui::Separator();
            ImGui::PopID();
        }

        ImGui::PopID();


        // Управление движением механиков
        ImGui::Separator();
        ImGui::Text("Animation");

        ImGui::Checkbox(
            "Animation",
            &animation_enabled
        );

        // Приостанавливаем или продолжаем движение
        if (ImGui::Button(
            animation_paused ? "Resume" : "Pause"
        )) {
            animation_paused = !animation_paused;
        }

        // Возвращаем механиков в начальное положение
        ImGui::SameLine();

        if (ImGui::Button("Reset")) {
            animation_time = 0.0f;
        }

        // Скорость движения механиков
        ImGui::SliderFloat(
            "Speed",
            &animation_speed,
            0.1f,
            3.0f
        );

        // Обновляем время анимации
        if (animation_enabled && !animation_paused) {
            animation_time +=
                ImGui::GetIO().DeltaTime *
                animation_speed;
        }

        ImGui::End();
    }

    // Генерируем карту теней указанного источника света
    void renderShadowMap(
        VkCommandBuffer cmd,
        ShadowResources& shadow_map,
        float depth_bias_constant,
        float depth_bias_slope,
        bool draw_geometry = true
    ) {

        // Переводим изображение в состояние записи.

        const VkImageMemoryBarrier depth_barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,

            // Какие предыдущие операции доступа необходимо учитывать
            // При повторной генерации учитываем чтение
            // карты теней в предыдущем кадре
            .srcAccessMask = shadow_map.initialized
                ? VK_ACCESS_SHADER_READ_BIT
                : 0u,

            // Какие последующие операции доступа синхронизируем
			// При записи в карту теней учитываем чтение и запись
            .dstAccessMask =
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,

            // Первый кадр начинается с неопределённого состояния
            .oldLayout = shadow_map.initialized
                ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                : VK_IMAGE_LAYOUT_UNDEFINED,

            .newLayout =
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,

            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

            .image = shadow_map.depth_image,

            // Какую часть изображения синхронизируем
            .subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,

                .baseMipLevel = 0,
                .levelCount = 1,

                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        };

        vkCmdPipelineBarrier(
            cmd,

            shadow_map.initialized
            ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,

            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
            VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,

            0,

            0, nullptr,

            0, nullptr,

            1, &depth_barrier
        );

        // Описываем изображение глубины.

        const VkRenderingAttachmentInfo depth_attachment{
            .sType =
                VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,

            .imageView = shadow_map.depth_image_view,

            .imageLayout =
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,

            // Очищаем карту теней перед каждой генерацией
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,

            // Сохраняем результат записи глубины
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,

            .clearValue = {
                .depthStencil = {1.0f, 0}
            },
        };

        // Описываем динамический рендеринг.

        const VkRenderingInfo rendering_info{
            .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,

            .renderArea = {
                .offset = {0, 0},

                .extent = {
                    shadow_map_size,
                    shadow_map_size
                },
            },

            .layerCount = 1,

            // Цветовые изображения отсутствуют
            .colorAttachmentCount = 0,

            .pDepthAttachment = &depth_attachment,
        };

        // Начинаем динамический рендеринг.
        vkCmdBeginRendering(cmd, &rendering_info);

        // Подключаем графический конвейер теней

        vkCmdBindPipeline(
            cmd,
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            shadow_pipeline
        );

        // Устанавливаем динамические параметры

        const VkViewport viewport{
            .x = 0.0f,
            .y = 0.0f,

            .width = float(shadow_map_size),
            .height = float(shadow_map_size),

            .minDepth = 0.0f,
            .maxDepth = 1.0f,
        };

        vkCmdSetViewport(
            cmd,
            0,
            1,
            &viewport
        );

        const VkRect2D scissor{
            .offset = {0, 0},

            .extent = {
                shadow_map_size,
                shadow_map_size
            },
        };

        vkCmdSetScissor(
            cmd,
            0,
            1,
            &scissor
        );

        // Устанавливаем смещение глубины текущего источника (регулируются через интерфейс)
        vkCmdSetDepthBias(
            cmd,
            depth_bias_constant,
            0.0f,
            depth_bias_slope
        );
        // Подключаем вершинный и индексный буферы

        const VkDeviceSize offset = 0;

        vkCmdBindVertexBuffers(
            cmd,
            0,
            1,
            &vk_vertex_buffer,
            &offset
        );

        vkCmdBindIndexBuffer(
            cmd,
            vk_index_buffer,
            0,
            VK_INDEX_TYPE_UINT32
        );

        // Рисуем геометрию всей сцены.

        for (
            uint32_t i = 0;
            draw_geometry && i < scene_objects.size();
            ++i
            ) {

            const SceneObject& object = scene_objects[i];

            // Вместо обычных данных сцены привязываем
            // Uniform Buffer матрицы проекции теней
            const VkDescriptorSet descriptor_sets[] = {
                shadow_map.descriptor_set,
                vk_model_texture_sets[0],
            };

            // Смещение данных текущей модели
            const uint32_t dynamic_offset =
                static_cast<uint32_t>(
                    i * vk_buffer_model_uniforms_sizeof
                    );

            vkCmdBindDescriptorSets(
                cmd,
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                vk_pipeline_layout,
                0,
                2,
                descriptor_sets,
                1,
                &dynamic_offset
            );

            // Записываем глубину текущего объекта
            vkCmdDrawIndexed(
                cmd,
                object.mesh.index_count,
                1,
                object.mesh.first_index,
                0,
                0
            );
        }

        // Завершаем динамический рендеринг
        vkCmdEndRendering(cmd);

        // Переводим карту теней в состояние чтения.

        const VkImageMemoryBarrier sampled_barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,

            // Ожидаем завершения записи глубины
            .srcAccessMask =
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,

            // Разрешаем чтение из фрагментного шейдера
            .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,

            .oldLayout =
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,

            .newLayout =
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,

            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

            .image = shadow_map.depth_image,

            .subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,

                .baseMipLevel = 0,
                .levelCount = 1,

                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        };

        vkCmdPipelineBarrier(
            cmd,

            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
            VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,

            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,

            0,

            0, nullptr,

            0, nullptr,

            1, &sampled_barrier
        );

        // Карта теней успешно записана в команды текущего кадра
        shadow_map.initialized = true;
    }

    void render(const graphics::internal::FrameData& fd) {
        auto& context = graphics::internal::context;

        // Начинаем запись команд
        VkCommandBufferBeginInfo beginInfo{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        };

        vkBeginCommandBuffer(fd.command_buffer, &beginInfo);



        // Переводим градусы в радианы
        const float degToRad = 3.14159265f / 180.0f;

        // Обновляем положение и материалы объектов сцены
        updateSceneObjects();

        // Переводим углы поворота камеры из градусов в радианы
        float camera_angle_x = camera_rotation[0] * degToRad;
        float camera_angle_y = camera_rotation[1] * degToRad;
        float camera_angle_z = camera_rotation[2] * degToRad;

        // Матрица вида — обратное преобразование камеры:
        // сначала обратное перемещение, затем обратные повороты
        Mat4 view = multiply(
            rotationZ(-camera_angle_z),
            multiply(
                rotationY(-camera_angle_y),
                multiply(
                    rotationX(-camera_angle_x),
                    translation(
                        -camera_position[0],
                        -camera_position[1],
                        -camera_position[2]
                    )
                )
            )
        );

        // Соотношение сторон окна
        float aspect =
            float(context.swapchain_extent.width) /
            float(context.swapchain_extent.height);

        // Выбираем матрицу проекции
        Mat4 projection = use_perspective
            ? perspective(aspect, camera_fov)
            : orthographic(aspect);

        // Матрица View-Projection общая для всех объектов сцены
        Mat4 view_projection = multiply(projection, view);

        // Формируем матрицу проекции относительно солнца
        const Mat4 shadow_matrix = calculateShadowMatrix();

        // Проверяем наличие корректного прожекторного источника
        bool spot_shadow_valid = false;

        // Формируем матрицу проекции прожектора
        const Mat4 spot_shadow_matrix =
            calculateSpotShadowMatrix(spot_shadow_valid);

        // Заполняем Uniform Buffer генерации теней
        ShadowUniforms shadow_ubo{};

        std::memcpy(
            shadow_ubo.shadow_projection,
            shadow_matrix.data,
            sizeof(shadow_matrix.data)
        );

        // Записываем матрицу в доступную CPU память
        std::memcpy(
            shadow.uniform_buffer_memory,
            &shadow_ubo,
            sizeof(shadow_ubo)
        );

        // Делаем данные доступными GPU
        vmaFlushAllocation(
            context.allocator,
            shadow.uniform_buffer_allocation,
            0,
            sizeof(shadow_ubo)
        );

        // Заполняем Uniform Buffer карты теней прожектора
        ShadowUniforms spot_shadow_ubo{};

        std::memcpy(
            spot_shadow_ubo.shadow_projection,
            spot_shadow_matrix.data,
            sizeof(spot_shadow_matrix.data)
        );

        // Записываем матрицу в буфер прожектора
        std::memcpy(
            spot_shadow.uniform_buffer_memory,
            &spot_shadow_ubo,
            sizeof(spot_shadow_ubo)
        );

        // Делаем данные доступными GPU
        vmaFlushAllocation(
            context.allocator,
            spot_shadow.uniform_buffer_allocation,
            0,
            sizeof(spot_shadow_ubo)
        );

        // Заполняем общие данные сцены
        SceneUniforms scene_ubo{};

        std::memcpy(
            scene_ubo.view_projection,
            view_projection.data,
            sizeof(view_projection.data)
        );

        // Передаём матрицу проекции теней основным шейдерам
        std::memcpy(
            scene_ubo.shadow_projection,
            shadow_matrix.data,
            sizeof(shadow_matrix.data)
        );

        // Передаём матрицу проекции прожекторных теней
        std::memcpy(
            scene_ubo.spot_shadow_projection,
            spot_shadow_matrix.data,
            sizeof(spot_shadow_matrix.data)
        );

        // Передаём положение камеры
        std::memcpy(
            scene_ubo.camera_position,
            camera_position,
            sizeof(camera_position)
        );

        // Передаём направление направленного источника
        std::memcpy(
            scene_ubo.directional_light_direction,
            light_direction,
            sizeof(light_direction)
        );

        // Цвет источника умножаем на его интенсивность
        for (int i = 0; i < 3; ++i) {
            scene_ubo.directional_light_color[i] =
                light_color[i] * light_intensity;
        }

        // Передаём фоновое освещение
        std::memcpy(
            scene_ubo.ambient_light,
            ambient_color,
            sizeof(ambient_color)
        );

        // Передаём количество активных точечных источников
        scene_ubo.point_light_count =
            static_cast<uint32_t>(point_lights.size());

        // Передаём количество активных прожекторов
        scene_ubo.spot_light_count =
            static_cast<uint32_t>(spot_lights.size());

        // Получаем доступ к памяти буфера сцены
        VmaAllocationInfo scene_allocation{};

        vmaGetAllocationInfo(
            context.allocator,
            vk_scene_uniform_buffer_allocation,
            &scene_allocation
        );

        // Копируем параметры сцены в Uniform Buffer
        std::memcpy(
            scene_allocation.pMappedData,
            &scene_ubo,
            sizeof(scene_ubo)
        );

        // Делаем изменения видимыми для GPU
        vmaFlushAllocation(
            context.allocator,
            vk_scene_uniform_buffer_allocation,
            0,
            sizeof(scene_ubo)
        );

        // Получаем доступ к памяти буфера модели
        VmaAllocationInfo model_allocation{};

        vmaGetAllocationInfo(
            context.allocator,
            vk_buffer_model_uniforms_allocation,
            &model_allocation
        );

        // Получаем адрес памяти динамического UBO
        vk_buffer_model_uniforms_memory =
            static_cast<uint8_t*>(model_allocation.pMappedData);

        // Генерируем карту теней направленного света (солнца).
        renderShadowMap(
            fd.command_buffer,
            shadow,
            shadow_depth_bias_constant,
            shadow_depth_bias_slope
        );

        // Генерируем карту теней прожекторного света.
        renderShadowMap(
            fd.command_buffer,
            spot_shadow,
            spot_shadow_depth_bias_constant,
            spot_shadow_depth_bias_slope,
            spot_shadow_valid
        );

        // Задаём цвет фона и глубину
        VkClearValue clearValues[2]{};

        clearValues[0].color =
        { {0.1f, 0.1f, 0.1f, 1.0f} };

        clearValues[1].depthStencil =
        { 1.0f, 0 };

        // Описываем проход отрисовки
        VkRenderPassBeginInfo renderPassInfo{
            .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = context.render_pass,
            .framebuffer = fd.framebuffer,
            .renderArea = {
                .offset = {0, 0},
                .extent = context.swapchain_extent,
            },
            .clearValueCount = 2,
            .pClearValues = clearValues,
        };

        // Начинаем проход отрисовки
        vkCmdBeginRenderPass(
            fd.command_buffer,
            &renderPassInfo,
            VK_SUBPASS_CONTENTS_INLINE
        );

        // Указываем графический конвейер
        vkCmdBindPipeline(
            fd.command_buffer,
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            vk_pipeline
        );

        // Задаём область вывода
        const VkViewport viewport{
            .x = 0.0f,
            .y = 0.0f,
            .width = float(context.swapchain_extent.width),
            .height = float(context.swapchain_extent.height),
            .minDepth = 0.0f,
            .maxDepth = 1.0f,
        };

        vkCmdSetViewport(fd.command_buffer, 0, 1, &viewport);

        // Ограничиваем рисование размерами изображения
        const VkRect2D scissor{
            .offset = {0, 0},
            .extent = context.swapchain_extent,
        };

        vkCmdSetScissor(fd.command_buffer, 0, 1, &scissor);

        // Подключаем Vertex Buffer
        const VkDeviceSize offset = 0;

        vkCmdBindVertexBuffers(
            fd.command_buffer,
            0,
            1,
            &vk_vertex_buffer,
            &offset
        );

        // Подключаем Index Buffer
        vkCmdBindIndexBuffer(
            fd.command_buffer,
            vk_index_buffer,
            0,
            VK_INDEX_TYPE_UINT32
        );

        // Заполняем динамический UBO всех объектов сцены (отрисовка объектов)
        for (uint32_t i = 0; i < scene_objects.size(); ++i) {

            const SceneObject& object = scene_objects[i];

            ModelUniform uniforms{};

            // Матрица преобразования объекта
            std::memcpy(
                uniforms.model,
                object.model.data,
                sizeof(uniforms.model)
            );

            // Основной цвет материала
            std::memcpy(
                uniforms.albedo,
                object.color.data(),
                sizeof(uniforms.albedo)
            );

            // Параметры зеркального отражения
            std::memcpy(
                uniforms.specular,
                material_specular,
                sizeof(uniforms.specular)
            );

            uniforms.alpha = material_alpha;

            // Определяем необходимость текстурирования
            uniforms.use_texture =
                object.use_texture ? 1u : 0u;

            // Записываем данные с индивидуальным смещением
            std::memcpy(
                vk_buffer_model_uniforms_memory +
                i * vk_buffer_model_uniforms_sizeof,
                &uniforms,
                sizeof(uniforms)
            );
        }

        // Делаем данные всех объектов доступными GPU
        vmaFlushAllocation(
            context.allocator,
            vk_buffer_model_uniforms_allocation,
            0,
            vk_buffer_model_uniforms_sizeof *
            scene_objects.size()
        );

        // Подготавливаем массив точечных источников для GPU
        std::array<PointLightGpu, MAX_POINT_LIGHTS> gpu_point_lights{};

        for (std::size_t i = 0; i < point_lights.size(); ++i) {
            for (int j = 0; j < 3; ++j) {
                // Копируем положение источника
                gpu_point_lights[i].position[j] =
                    point_lights[i].position[j];

                // Учитываем интенсивность источника в его цвете
                gpu_point_lights[i].color[j] =
                    point_lights[i].color[j] * point_lights[i].intensity;
            }
        }

        // Получаем доступ к памяти Storage Buffer
        VmaAllocationInfo point_allocation{};

        vmaGetAllocationInfo(
            context.allocator,
            vk_point_lights_buffer_allocation,
            &point_allocation
        );

        // Копируем массив источников в Storage Buffer
        std::memcpy(
            point_allocation.pMappedData,
            gpu_point_lights.data(),
            sizeof(gpu_point_lights)
        );

        // Делаем изменения видимыми для GPU
        vmaFlushAllocation(
            context.allocator,
            vk_point_lights_buffer_allocation,
            0,
            VK_WHOLE_SIZE
        );

        // Подготавливаем данные прожекторов для GPU
        std::array<SpotLightGpu, MAX_SPOT_LIGHTS> gpu_spot_lights{};

        for (std::size_t i = 0; i < spot_lights.size(); ++i) {
            for (int j = 0; j < 3; ++j) {

                // Копируем положение прожектора
                gpu_spot_lights[i].position[j] =
                    spot_lights[i].position[j];

                // Копируем направление прожектора
                gpu_spot_lights[i].direction[j] =
                    spot_lights[i].direction[j];

                // Учитываем интенсивность в цвете
                gpu_spot_lights[i].color[j] =
                    spot_lights[i].color[j] *
                    spot_lights[i].intensity;
            }

            // Передаём углы конуса в градусах
            gpu_spot_lights[i].inner_angle =
                spot_lights[i].inner_angle;

            gpu_spot_lights[i].outer_angle =
                spot_lights[i].outer_angle;
        }

        // Получаем доступ к памяти Storage Buffer прожекторов
        VmaAllocationInfo spot_allocation{};

        vmaGetAllocationInfo(
            context.allocator,
            vk_spot_lights_buffer_allocation,
            &spot_allocation
        );

        // Копируем массив прожекторов в буфер
        std::memcpy(
            spot_allocation.pMappedData,
            gpu_spot_lights.data(),
            sizeof(gpu_spot_lights)
        );

        // Делаем записанные данные видимыми для GPU
        vmaFlushAllocation(
            context.allocator,
            vk_spot_lights_buffer_allocation,
            0,
            VK_WHOLE_SIZE
        );

        // Рисуем все объекты сцены
        for (uint32_t i = 0; i < scene_objects.size(); ++i) {

            const SceneObject& object = scene_objects[i];

            // Выбираем набор дескрипторов материала
            const VkDescriptorSet descriptor_sets[] = {
                vk_scene_descriptor_set,
                vk_model_texture_sets[
                    object.use_texture ? selected_team : 0
                ],
            };

            // Вычисляем смещение данных текущей модели
            const uint32_t dynamic_offset =
                static_cast<uint32_t>(
                    i * vk_buffer_model_uniforms_sizeof
                    );

            // Привязываем наборы дескрипторов
            vkCmdBindDescriptorSets(
                fd.command_buffer,
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                vk_pipeline_layout,
                0,
                2,
                descriptor_sets,
                1,
                &dynamic_offset
            );

            // Рисуем геометрию текущего объекта
            vkCmdDrawIndexed(
                fd.command_buffer,
                object.mesh.index_count,
                1,
                object.mesh.first_index,
                0,
                0
            );
        }

        // Рисуем интерфейс ImGui поверх трёхмерной сцены
        ImGui_ImplVulkan_RenderDrawData(
            ImGui::GetDrawData(),
            fd.command_buffer
        );

        // Завершаем общий проход отрисовки
        vkCmdEndRenderPass(fd.command_buffer);

        // Завершаем запись команд
        vkEndCommandBuffer(fd.command_buffer);
    }

} // namespace application