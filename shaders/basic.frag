#version 450

// Входные данные из вершинного шейдера
layout(location = 0) in vec3 fragWorldPosition;
layout(location = 1) in vec3 fragWorldNormal;

// Интерполированные текстурные координаты
layout(location = 2) in vec2 fragUV;

// Итоговый цвет фрагмента
layout(location = 0) out vec4 outColor;

// Общие данные сцены
layout(std140, set = 0, binding = 0) uniform SceneUniforms {
    mat4 view_projection;
    vec3 camera_position;
    vec3 directional_light_direction;
    vec3 directional_light_color;
    vec3 ambient_light;
    uint point_light_count;
    uint spot_light_count;
} scene_uniforms;

// Данные материала модели
layout(std140, set = 1, binding = 0) uniform ModelUniform {
    mat4 model;
    vec3 albedo;
    vec3 specular;
    float alpha;
} model_uniforms;

// Текстура альбедо модели
layout(set = 1, binding = 1) uniform sampler2D albedo_texture;

// Push-константы для управления текстурным эффектом
layout(push_constant) uniform SamplingPushConstants {
    bool shader_flag;
    float time;
} sampling_constants;

// Структура точечного источника света
struct PointLight {
    vec3 position;
    vec3 color;
};

// Массив точечных источников в Storage Buffer
layout(std430, set = 0, binding = 1) buffer PointLights {
    PointLight point_lights[];
};

// Структура прожекторного источника света
struct SpotLight {
    vec3 position;
    vec3 color;
    vec3 direction;
    float inner_angle;
    float outer_angle;
};

// Массив прожекторов в Storage Buffer
layout(std430, set = 0, binding = 2) readonly buffer SpotLights {
    SpotLight spot_lights[];
};

void main() {

// Получаем исходный цвет текстуры
vec3 texel_color = texture(albedo_texture, fragUV).rgb;

// Выполняем нетривиальное сэмплирование, если эффект включён
if (sampling_constants.shader_flag) {

    // Текущее время анимации
    float t = sampling_constants.time;

    // Первые текстурные координаты с волнообразным искажением
    vec2 uv_first = fragUV + 0.08 * vec2(
        sin(fragUV.y * 8.0 + t),
        cos(fragUV.x * 8.0 + t)
    );

    // Вторые координаты с масштабированием и движением
    vec2 uv_second = fragUV * 2.0 + vec2(
        0.15 * sin(t * 0.7),
        0.15 * cos(t * 0.9)
    );

    // Возвращаем координаты в диапазон от 0 до 1
    uv_first = fract(uv_first);
    uv_second = fract(uv_second);

    // Дважды сэмплируем одно изображение
    vec3 color_first =
        texture(albedo_texture, uv_first).rgb;

    vec3 color_second =
        texture(albedo_texture, uv_second).rgb;

    // Вычисляем меняющийся во времени коэффициент смешивания
    float blend_factor = 0.5 + 0.5 * sin(t);

    // Смешиваем две выборки одной текстуры
    texel_color = mix(
        color_first,
        color_second,
        blend_factor
    );

    // Модулируем RGB-компоненты цвета во времени
    vec3 color_modulation = 0.7 + 0.3 * cos(
        t + vec3(0.0, 2.094, 4.188)
    );

    texel_color *= color_modulation;
}

// Учитываем цвет материала при вычислении освещения
vec3 sampled_albedo =
    texel_color * model_uniforms.albedo;

    // Нормализуем нормаль поверхности
    vec3 n = normalize(fragWorldNormal);

    // Направление от поверхности к источнику света
    vec3 lightVector =
        -scene_uniforms.directional_light_direction;

    float lightLength = length(lightVector);

    vec3 l = lightLength > 0.0001
        ? lightVector / lightLength
        : vec3(0.0);

    // Направление от поверхности к камере
    vec3 v = normalize(
        scene_uniforms.camera_position - fragWorldPosition
    );

    // Диффузная составляющая по закону Ламберта
    float diffuseFactor = max(dot(n, l), 0.0);

    vec3 diffuse =
        sampled_albedo * diffuseFactor;

    // Зеркальная составляющая по Блинну — Фонгу
    float specularFactor = 0.0;

    if (diffuseFactor > 0.0) {
        // Половинчатый вектор между светом и наблюдателем
        vec3 sum = l + v;

        if (length(sum) > 0.0001) {
            vec3 h = normalize(sum);

            specularFactor = pow(
                max(dot(n, h), 0.0),
                model_uniforms.alpha
            );
        }
    }

    vec3 specular =
        model_uniforms.specular * specularFactor;

    // Суммируем диффузное и зеркальное отражения
    vec3 directionalLight =
        scene_uniforms.directional_light_color *
        (diffuse + specular);

    // Фоновое освещение
    vec3 ambient =
        scene_uniforms.ambient_light *
        sampled_albedo;

    // Итоговый цвет по модели Блинна — Фонга
    vec3 result = ambient + directionalLight;

    // Вычисляем вклад каждого точечного источника света
    for (uint i = 0u; i < scene_uniforms.point_light_count; ++i) {

        // Вектор от фрагмента к точечному источнику
        vec3 lightVector =
            point_lights[i].position - fragWorldPosition;

        // Квадрат расстояния до источника
        float distanceSquared = dot(lightVector, lightVector);

        // Исключаем деление на ноль
        if (distanceSquared < 0.0001) {
            continue;
        }

        // Единичный вектор направления на источник
        vec3 lPoint = normalize(lightVector);

        // Диффузная составляющая по закону Ламберта
        float diffusePoint = max(dot(n, lPoint), 0.0);

        // Зеркальная составляющая по Блинну — Фонгу
        float specularPoint = 0.0;

        if (diffusePoint > 0.0) {
            vec3 halfVector = lPoint + v;

            if (length(halfVector) > 0.0001) {
                vec3 h = normalize(halfVector);

                specularPoint = pow(
                    max(dot(n, h), 0.0),
                    model_uniforms.alpha
                );
            }
        }

        // Затухание по закону обратных квадратов
        float attenuation = 1.0 / max(distanceSquared, 0.01);

        // Итоговый вклад точечного источника
        vec3 pointColor =
            point_lights[i].color * attenuation *
            (
                sampled_albedo * diffusePoint +
                model_uniforms.specular * specularPoint
            );

        // Добавляем освещение к уже вычисленному цвету
        result += pointColor;
    }

    // Перебираем активные прожекторные источники
    for (uint i = 0u; i < scene_uniforms.spot_light_count; ++i) {

        // Вектор от фрагмента к прожектору
        vec3 lightVector =
            spot_lights[i].position - fragWorldPosition;

        // Квадрат расстояния до прожектора
        float distanceSquared = dot(lightVector, lightVector);

        // Исключаем нулевое расстояние
        if (distanceSquared < 0.000001) {
            continue;
        }

        // Направление от фрагмента к прожектору
        vec3 lSpot = normalize(lightVector);

        // Направление оси светового конуса
        vec3 rawDirection = spot_lights[i].direction;

        if (length(rawDirection) < 0.0001) {
            continue;
        }

        vec3 spotDirection = normalize(rawDirection);

        // Косинус угла между осью конуса и лучом к фрагменту
        float cosTheta = dot(-lSpot, spotDirection);

        // Переводим углы в радианы и вычисляем косинусы
        float cosInner = cos(
            radians(spot_lights[i].inner_angle)
        );

        float cosOuter = cos(
            radians(spot_lights[i].outer_angle)
        );

        // Вычисляем коэффициент попадания внутрь конуса
        float coneFactor;

        if (spot_lights[i].outer_angle >
            spot_lights[i].inner_angle) {

            // Плавный переход между внутренним и внешним углами
            coneFactor = smoothstep(
                cosOuter,
                cosInner,
                cosTheta
            );
        } else {
            // Резкая граница при равных углах
            coneFactor = step(cosInner, cosTheta);
        }

        // Если фрагмент вне конуса, свет отсутствует
        if (coneFactor <= 0.0) {
            continue;
        }

        // Диффузное освещение по закону Ламберта
        float diffuseSpot = max(dot(n, lSpot), 0.0);

        // Зеркальное отражение по Блинну — Фонгу
        float specularSpot = 0.0;

        if (diffuseSpot > 0.0) {
            vec3 halfVector = lSpot + v;

            if (length(halfVector) > 0.0001) {
                vec3 h = normalize(halfVector);

                specularSpot = pow(
                    max(dot(n, h), 0.0),
                    model_uniforms.alpha
                );
            }
        }

        // Затухание по закону обратных квадратов
        float attenuation = 1.0 / max(distanceSquared, 0.01);

        // Вычисляем вклад прожекторного источника
        vec3 spotColor =
            spot_lights[i].color *
            attenuation *
            coneFactor *
            (
                sampled_albedo * diffuseSpot +
                model_uniforms.specular * specularSpot
            );

        // Прибавляем вклад к итоговому освещению
        result += spotColor;
    }

    outColor = vec4(result, 1.0);
}
