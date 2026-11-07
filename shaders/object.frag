#version 450

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;

layout(set = 0, binding = 0) uniform Uniforms {
	mat4 model;
	mat4 view_projection;
	mat4 normal_matrix;
	vec4 camera_position;
	vec4 light_direction; // направление НА источник
	vec4 light_color;     // rgb -- цвет, w -- интенсивность
	vec4 ambient;         // rgb -- цвет, w -- интенсивность
	vec4 specular;        // rgb -- цвет блика, w -- коэффициент блика
} u;

layout(set = 0, binding = 1) uniform sampler2D albedo_texture;
layout(set = 0, binding = 2) uniform sampler2D specular_texture;
layout(set = 0, binding = 3) uniform sampler2D emissive_texture;

layout(push_constant) uniform SamplingParameters {
	uint animated;
	float time;
	float strength;
	float emissive_strength;
} sampling;

layout(location = 0) out vec4 out_color;

void main() {
	// После интерполяции длина нормали уже не единичная.
	vec3 n = normalize(in_normal);
	const vec3 v = normalize(u.camera_position.xyz - in_position);

	// Отсечение граней выключено, так что видна может быть и обратная сторона.
	// Для неё нормаль разворачивается к наблюдателю, иначе грань будет чёрной.
	if (dot(n, v) < 0.0) {
		n = -n;
	}

	const vec3 l = normalize(u.light_direction.xyz);

	// Модель Блинн-Фонга: рассеянная составляющая по закону Ламберта, зеркальная --
	// через вектор полупути между направлением на свет и на наблюдателя.
	const float diffuse = max(dot(n, l), 0.0);
	const vec3 h = normalize(l + v);
	const float specular = (diffuse > 0.0)
	                     ? pow(max(dot(n, h), 0.0), max(u.specular.w, 1.0))
	                     : 0.0;

	const vec3 light = u.light_color.rgb * u.light_color.w;

	vec2 uv = in_uv;
	vec3 albedo = texture(albedo_texture, uv).rgb;
	if (sampling.animated != 0u) {
		// Две выборки того же изображения: волновое искажение и встречное
		// движение второго слоя. Цвет дополнительно модулируется во времени.
		uv += sampling.strength * 0.08 * vec2(
			sin(6.283185 * in_uv.y + sampling.time),
			cos(6.283185 * in_uv.x + sampling.time));
		const vec2 second_uv = in_uv * 2.0 + vec2(sampling.time * 0.07, -sampling.time * 0.05);
		const vec3 first = texture(albedo_texture, uv).rgb;
		const vec3 second = texture(albedo_texture, second_uv).rgb;
		const vec3 modulation = 0.75 + 0.25 * cos(vec3(0.0, 2.0, 4.0) + sampling.time);
		albedo = mix(first, second, 0.5 * sampling.strength) *
		         mix(vec3(1.0), modulation, sampling.strength);
	}

	// Маска блика читается в линейном пространстве. Чёрная служебная карта
	// обнуляет соответствующий вклад, в том числе при включённой анимации.
	const vec3 specular_mask = texture(specular_texture, uv).rgb;
	const vec3 emission = texture(emissive_texture, uv).rgb * sampling.emissive_strength;
	const vec3 color = u.ambient.rgb * u.ambient.w * albedo +
	                   light * (albedo * diffuse + u.specular.rgb * specular_mask * specular) + emission;

	out_color = vec4(color, 1.0);
}
