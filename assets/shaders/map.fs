IN vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 uSize;
uniform vec2 uSun;
uniform float uTime;
uniform float uDots;
uniform vec3 uAccent;

const float PI = 3.14159265;

float hash(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5453); }

vec3 sphere(vec2 lonlat) { return vec3(cos(lonlat.y) * cos(lonlat.x), cos(lonlat.y) * sin(lonlat.x), sin(lonlat.y)); }

void main()
{
    vec2 uv = fragTexCoord;
    vec2 cs = vec2(1.0 / uDots, 2.0 / uDots);
    vec2 ci = floor(uv / cs);
    vec2 c = (ci + 0.5) * cs;
    vec2 f = (uv - c) / cs;
    float cellPx = uSize.x / uDots;

    vec3 sun = sphere(uSun);
    float sunHere = dot(sphere(vec2((uv.x - 0.5) * 2.0 * PI, (0.5 - uv.y) * PI)), sun);
    float sunDot = dot(sphere(vec2((c.x - 0.5) * 2.0 * PI, (0.5 - c.y) * PI)), sun);
    float day = smoothstep(-0.10, 0.10, sunDot);

    float land = TEX(texture0, c).r;
    float isLand = smoothstep(0.35, 0.6, land);

    float rad = mix(0.13, 0.34, isLand) * (0.85 + 0.15 * day);
    float d = (length(f) - rad) * cellPx;
    float dotA = clamp(0.5 - d, 0.0, 1.0);

    vec3 dayLand = mix(vec3(0.85, 0.87, 0.91), uAccent, 0.35 + 0.25 * sin(c.x * 9.0 + c.y * 7.0));
    vec3 nightLand = vec3(0.42, 0.48, 0.60);
    float city = step(0.86, hash(ci)) * isLand * (1.0 - day);
    float tw = 0.6 + 0.4 * sin(uTime * (0.7 + hash(ci + 3.0) * 2.0) + hash(ci) * 50.0);
    vec3 lights = vec3(0.92, 0.80, 0.55) * city * tw;
    vec3 landCol = mix(nightLand, dayLand, day) + lights;
    vec3 seaCol = mix(vec3(0.30, 0.36, 0.46), vec3(0.51, 0.63, 0.76), day);
    vec3 dc = mix(seaCol, landCol, isLand);
    float alpha = dotA * mix(mix(0.22, 0.45, day), mix(0.55, 1.0, day), isLand);

    float term = exp(-abs(sunHere) * 18.0) * 0.30;
    float sunGlow = exp(-(1.0 - sunHere) * 9.0) * 0.30;
    vec3 col = dc * alpha + uAccent * term + vec3(0.92, 0.80, 0.55) * sunGlow;
    float a = clamp(alpha + term + sunGlow, 0.0, 1.0);
    OUT = vec4(col / max(a, 0.001), a);
}
