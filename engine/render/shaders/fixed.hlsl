// The fixed-function pipeline of OpenGL 2.1 as far as the game uses it (ADR ROBO-441). Register spaces are SDL_GPU's.
// After a change run compile.sh and commit shaders.inc. The blocks match src/gpu.h.

// Vertices arrive in eye space, so draws with different model views share a batch
cbuffer View : register(b0, space1)
{
	float4x4 projection;
	float4 maskS; // eye planes of texture unit 1
	float4 maskT;
};

struct Light
{
	float4 position; // eye space; w 0 is a direction
	float4 ambient;
	float4 diffuse;
	float4 specular;
};

cbuffer Lighting : register(b1, space1)
{
	float4 ambient;
	float4 diffuse;
	float4 specular;
	float4 emission;
	Light lights[8];
	float shininess;
	int lightCount;
	int lit;
	int colorMaterial; // the vertex colour is the ambient and diffuse material
};

struct Vertex
{
	[[vk::location(0)]] float3 position : TEXCOORD0;
	[[vk::location(1)]] float2 uv : TEXCOORD1;
	[[vk::location(2)]] float3 normal : TEXCOORD2;
	[[vk::location(3)]] float4 color : TEXCOORD3;
};

struct Varying
{
	[[vk::location(0)]] float4 color : TEXCOORD0;
	[[vk::location(1)]] float4 uv : TEXCOORD1; // unit 0, unit 1
	[[vk::location(2)]] float distance : TEXCOORD2;
	// The same inside the covered part of the pixel, for the world. With MSAA a pixel's middle can be off the surface, on
	// the next picture of an atlas. Centroid stays on it, but blurs along the diagonal of a rectangle, which shows in text.
	[[vk::location(3)]] centroid float4 worldUv : TEXCOORD3;
	[[vk::location(4)]] nointerpolation float world : TEXCOORD4; // 0 in the interface
	float4 position : SV_Position;
};

float4 light(float3 eye, float3 normal, float4 color)
{
	const float4 matAmbient = colorMaterial ? color : ambient;
	const float4 matDiffuse = colorMaterial ? color : diffuse;
	float3 sum = emission.rgb + 0.2 * matAmbient.rgb; // OpenGL's default scene light
	for (int i = 0; i < lightCount; ++i)
	{
		const Light l = lights[i];
		const float3 toLight = normalize(l.position.xyz - eye * l.position.w);
		const float facing = dot(normal, toLight);
		sum += matAmbient.rgb * l.ambient.rgb + max(facing, 0) * matDiffuse.rgb * l.diffuse.rgb;
		if (facing > 0)
		{
			const float shine = max(dot(normal, normalize(toLight + float3(0, 0, 1))), 0);
			sum += (shininess > 0 ? pow(shine, shininess) : 1) * specular.rgb * l.specular.rgb;
		}
	}
	return float4(sum, matDiffuse.a);
}

Varying vertexMain(Vertex v)
{
	Varying o;
	const float4 eye = float4(v.position, 1);
	o.position = mul(projection, eye);
	o.position.z = (o.position.z + o.position.w) * 0.5; // OpenGL's depth runs from -1 to 1
	o.color = saturate(lit ? light(v.position, v.normal, v.color) : v.color);
	o.uv = o.worldUv = float4(v.uv, dot(maskS, eye), dot(maskT, eye));
	o.world = projection[3][2] != 0; // perspective
	o.distance = abs(eye.z);
	return o;
}

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> image : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState imageSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> mask : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState maskSampler : register(s1, space2);

cbuffer Fragment : register(b0, space3)
{
	float4 fogColor; // a 0: no fog
	float fogStart;
	float fogEnd;
	float alphaAbove; // smaller or equal alpha is not drawn
	float lodBias;
	float seamless; // 1: GL_TEXTURE_SEAMLESS
};

float4 fragmentMain(Varying v) : SV_Target0
{
	const float4 dx = ddx(v.uv), dy = ddy(v.uv);
	float4 texels = image.SampleBias(imageSampler, v.uv.xy, lodBias) * mask.Sample(maskSampler, v.uv.zw);
	if (v.world && !seamless && any(v.worldUv != v.uv))
	{
		// At a surface's edge. The mipmap still comes from the pixel's middle: centroid jumps from pixel to pixel here,
		// which made lines blink while the camera moved (ROBO-467)
		const float bias = exp2(lodBias);
		texels = image.SampleGrad(imageSampler, v.worldUv.xy, dx.xy * bias, dy.xy * bias) *
				 mask.SampleGrad(maskSampler, v.worldUv.zw, dx.zw, dy.zw);
	}
	float4 color = v.color * texels;
	if (color.a <= alphaAbove)
		discard;
	if (fogColor.a > 0)
		color.rgb = lerp(fogColor.rgb, color.rgb, saturate((fogEnd - v.distance) / (fogEnd - fogStart)));
	return color;
}
