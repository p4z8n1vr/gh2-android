#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 0) uniform sampler2D source;
layout(set = 0, binding = 1) uniform sampler2D history;

// Filters::Pass and history validity and AA quality (0 low, 1 medium, 2 high).
#ifdef GL_ES
uniform vec3 filterParams;
#else
layout(push_constant) uniform FilterPush { vec3 filterParams; };
#endif

vec3 readPixel(ivec2 p)
{
    return texelFetch(source, clamp(p, ivec2(0), textureSize(source, 0) - 1), 0).rgb;
}

float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

// FXAA: estimate the edge tangent from diagonal neighbours. Prefer a
// shorter span if the wide filter would cross into another surface.
vec3 fxaa(ivec2 p, vec3 center)
{
    float nw = luma(readPixel(p + ivec2(-1, -1)));
    float ne = luma(readPixel(p + ivec2(1, -1)));
    float sw = luma(readPixel(p + ivec2(-1, 1)));
    float se = luma(readPixel(p + ivec2(1, 1)));
    float lo = min(luma(center), min(min(nw, ne), min(sw, se)));
    float hi = max(luma(center), max(max(nw, ne), max(sw, se)));
    float quality = filterParams.z;
    float threshold = quality < 0.5 ? 0.20 : quality > 1.5 ? 0.0625 : 0.125;
    if (hi - lo < max(threshold * 0.25, hi * threshold))
        return center;

    vec2 dir = vec2(sw + se - nw - ne, nw + sw - ne - se);
    float reduce = max((nw + ne + sw + se) / 32.0, 1.0 / 128.0);
    dir /= min(abs(dir.x), abs(dir.y)) + reduce;
    float span = quality < 0.5 ? 4.0 : quality > 1.5 ? 12.0 : 8.0;
    vec2 stepUv = clamp(dir, vec2(-span), vec2(span)) / vec2(textureSize(source, 0));
    vec3 inner = 0.5 * (textureLod(source, vUv - stepUv / 6.0, 0.0).rgb +
                        textureLod(source, vUv + stepUv / 6.0, 0.0).rgb);
    if (quality < 0.5)
        return inner;
    vec3 wide = inner * 0.5 + 0.25 * (textureLod(source, vUv - stepUv * 0.5, 0.0).rgb +
                                     textureLod(source, vUv + stepUv * 0.5, 0.0).rgb);
    if (quality > 1.5)
    {
        vec3 extra = textureLod(source, vUv - stepUv / 3.0, 0.0).rgb +
                     textureLod(source, vUv + stepUv / 3.0, 0.0).rgb;
        wide = (4.0 * wide + extra) / 6.0;
    }
    return luma(wide) < lo || luma(wide) > hi ? inner : wide;
}

// The PS2 picture has no velocity buffer. Clip history to the current
// neighbourhood and reduce its weight at moving edges and sudden changes.
vec3 temporal(ivec2 p, vec3 center)
{
    if (filterParams.y == 0.0)
        return center;
    float quality = filterParams.z;
    vec3 lo = center, hi = center, sum = vec3(0.0), squared = vec3(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            if (quality < 0.5 && x != 0 && y != 0)
                continue;
            vec3 tap = readPixel(p + ivec2(x, y));
            squared += tap * tap;
            lo = min(lo, tap);
            hi = max(hi, tap);
            sum += tap;
        }
    vec3 mean = sum / (quality < 0.5 ? 5.0 : 9.0);
    if (quality > 1.5)
    {
        vec3 radius = 1.25 * sqrt(max(squared / 9.0 - mean * mean, vec3(0.0)));
        lo = max(lo, mean - radius);
        hi = min(hi, mean + radius);
    }
    vec3 past = texelFetch(history, p, 0).rgb;
    vec3 bounded = clamp(past, lo, hi);
    float change = luma(abs(past - mean));
    float stability = quality < 0.5 ? 0.72 : quality > 1.5 ? 0.93 : 0.86;
    float weight = mix(stability, 0.20, smoothstep(0.10, 0.55, change));
    return mix(center, bounded, weight);
}

// AMD FidelityFX Super Resolution 1. Edge-adaptive spatial upsampling
// (EASU) uses the four central gradients and a 12-tap anisotropic kernel.
float brightness(vec3 c)
{
    return c.g + (c.r + c.b) * 0.5;
}

void gradient(inout vec2 direction, inout float strength, float weight, vec3 center,
              vec3 left, vec3 right, vec3 above, vec3 below)
{
    vec2 a = vec2(brightness(left), brightness(above));
    vec2 b = vec2(brightness(right), brightness(below));
    vec2 delta = b - a;
    vec2 contrast = max(abs(b - brightness(center)), abs(a - brightness(center)));
    vec2 edge = min(abs(delta) / max(contrast, vec2(1e-5)), vec2(1.0));
    direction += delta * weight;
    strength += dot(edge, edge) * weight;
}

vec3 easu()
{
    vec2 at = vUv * vec2(textureSize(source, 0)) - 0.5;
    ivec2 base = ivec2(floor(at));
    vec2 f = fract(at);
    const ivec2 offsets[12] = ivec2[12](
                      ivec2(0,-1), ivec2(1,-1),
        ivec2(-1, 0), ivec2(0, 0), ivec2(1, 0), ivec2(2, 0),
        ivec2(-1, 1), ivec2(0, 1), ivec2(1, 1), ivec2(2, 1),
                      ivec2(0, 2), ivec2(1, 2));
    vec3 c[12];
    for (int i = 0; i < 12; ++i)
        c[i] = readPixel(base + offsets[i]);

    vec2 dir = vec2(0.0);
    float edge = 0.0;
    gradient(dir, edge, (1.0-f.x)*(1.0-f.y), c[3], c[2], c[4], c[0], c[7]);
    gradient(dir, edge, f.x*(1.0-f.y), c[4], c[3], c[5], c[1], c[8]);
    gradient(dir, edge, (1.0-f.x)*f.y, c[7], c[6], c[8], c[3], c[10]);
    gradient(dir, edge, f.x*f.y, c[8], c[7], c[9], c[4], c[11]);

    dir = dot(dir, dir) < 1.0 / 32768.0 ? vec2(1.0, 0.0) : normalize(dir);
    edge = edge * edge * 0.25;
    float stretch = 1.0 / max(abs(dir.x), abs(dir.y));
    vec2 scale = mix(vec2(1.0), vec2(stretch, 0.5), edge);
    float lobe = mix(0.5, 0.21, edge);
    vec3 total = vec3(0.0);
    float weights = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        vec2 d = vec2(offsets[i]) - f;
        vec2 rotated = vec2(dot(d, dir), dot(d, vec2(-dir.y, dir.x))) * scale;
        float r2 = min(dot(rotated, rotated), 1.0 / lobe);
        float window = 1.0 - lobe * r2;
        float baseWeight = 1.0 - (2.0 / 5.0) * r2;
        float weight = window * window * ((25.0 / 16.0) * baseWeight * baseWeight - 9.0 / 16.0);
        total += c[i] * weight;
        weights += weight;
    }
    vec3 lo = min(min(c[3], c[4]), min(c[7], c[8]));
    vec3 hi = max(max(c[3], c[4]), max(c[7], c[8]));
    return clamp(total / max(weights, 1e-5), lo, hi);
}

// Robust contrast-adaptive sharpening (RCAS), limited by the four
// neighbours to avoid clipping the sharpened result.
vec3 rcas(ivec2 p, vec3 center)
{
    vec3 n = readPixel(p - ivec2(0, 1));
    vec3 s = readPixel(p + ivec2(0, 1));
    vec3 e = readPixel(p + ivec2(1, 0));
    vec3 w = readPixel(p - ivec2(1, 0));
    vec3 lo = min(min(n, s), min(e, w));
    vec3 hi = max(max(n, s), max(e, w));
    vec3 limit = min(lo / max(4.0 * hi, vec3(1e-5)),
                     (1.0 - hi) / max(4.0 * (1.0 - lo), vec3(1e-5)));
    float amount = 0.75 * min(0.1875, min(limit.x, min(limit.y, limit.z)));
    return (center - amount * (n + s + e + w)) / (1.0 - 4.0 * amount);
}

void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    int mode = int(filterParams.x);
    if (mode == 2)
    {
        outColor = vec4(easu(), 1.0);
        return;
    }
    vec4 center = texelFetch(source, p, 0);
    vec3 color = mode == 0 ? fxaa(p, center.rgb) :
                 mode == 1 ? temporal(p, center.rgb) : rcas(p, center.rgb);
    outColor = vec4(color, mode == 3 ? 1.0 : center.a);
}
