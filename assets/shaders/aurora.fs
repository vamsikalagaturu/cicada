IN vec2 fragTexCoord;
uniform float uTime;
uniform vec2 uRes;
uniform vec3 uA;
uniform vec3 uB;

#define GLOWS 3
#define RADIUS 0.26  /* of the screen's height */
#define GAIN 0.16
#define SPEED 0.05
#define COLOUR 0.9   /* how much of the tab colours' saturation the glows keep */

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

/* A few soft lights drifting on slow, unrelated paths. Each one's outline is bent by noise so it never stays round,
 * and its colour wanders between the tab's two. */
void main()
{
    vec2 uv = fragTexCoord;
    float aspect = uRes.x / uRes.y;
    vec2 p = vec2(uv.x * aspect, uv.y);
    float t = uTime * SPEED;

    vec3 col = mix(vec3(0.196, 0.220, 0.271), vec3(0.137, 0.153, 0.192), smoothstep(0.0, 1.0, uv.y));
    vec3 glow = vec3(0.0);
    for (int i = 0; i < GLOWS; i++) {
        float s = float(i) * 7.31 + 1.7;
        vec2 c = vec2(aspect * (0.5 + 0.45 * sin(t * (0.31 + 0.07 * float(i)) + s)),
                      0.45 + 0.42 * sin(t * (0.23 + 0.05 * float(i)) + s * 1.9));
        vec2 d = p - c;
        /* sampled around a circle, so the outline closes without a seam */
        vec2 dir = d / max(length(d), 1e-4);
        float wob = 1.0 + 0.7 * (noise(dir * 1.6 + vec2(s + t * 0.5, s * 1.3 - t * 0.4)) - 0.5);
        float r = RADIUS * (0.75 + 0.5 * hash(vec2(s, 3.0))) * wob;
        float hue = 0.5 + 0.5 * sin(t * 0.7 + s * 2.3);
        glow += mix(uA, uB, hue) * exp(-dot(d, d) / (r * r));
    }
    glow = mix(vec3(dot(glow, vec3(0.299, 0.587, 0.114))), glow, COLOUR);
    col += glow * GAIN;
    /* dither: the dark gradient bands on 8-bit screens otherwise */
    col += (hash(gl_FragCoord.xy + fract(uTime)) - 0.5) / 255.0;
    OUT = vec4(col, 1.0);
}
