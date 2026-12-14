IN vec2 fragTexCoord;
uniform float uSize;
uniform float uH;
uniform float uM;
uniform float uS;
uniform float uTime;
uniform vec3 uAccent;

const float TAU = 6.2831853;

float segment(vec2 p, vec2 a, vec2 b)
{
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h);
}

vec2 dir(float turn) { return vec2(sin(turn * TAU), -cos(turn * TAU)); }

void main()
{
    vec2 p = (fragTexCoord - 0.5) * 2.0;
    float px = 2.0 / uSize;
    float r = length(p);
    float a = fract(atan(p.x, -p.y) / TAU);

    vec4 col = vec4(0.0);
    float face = 1.0 - smoothstep(0.97 - px, 0.97 + px, r);
    vec3 faceCol = mix(vec3(0.231, 0.259, 0.322), vec3(0.165, 0.184, 0.231), r);
    faceCol += vec3(0.06) * smoothstep(0.6, 0.0, length(p - vec2(-0.35, -0.45)));
    col = vec4(faceCol, face * 0.88);

    float rim = abs(r - 0.97) - 0.006;
    col.rgb = mix(col.rgb, vec3(0.30, 0.34, 0.42), 1.0 - smoothstep(-px, px, rim));
    col.a = max(col.a, 1.0 - smoothstep(-px, px, rim));

    float trail = fract(uS - a);
    float band = 1.0 - smoothstep(0.0, 0.035, abs(r - 0.93));
    float comet = exp(-trail * 5.0) * band;
    col.rgb += uAccent * comet * 0.9;

    float tick = abs(fract(a * 60.0 + 0.5) - 0.5) / 60.0 * TAU * r;
    bool major = abs(fract(a * 12.0 + 0.5) - 0.5) < 0.5 / 60.0 * 12.0 * 0.6;
    float inner = major ? 0.76 : 0.83;
    float tw = major ? 0.012 : 0.005;
    float td = max(tick - tw, max(inner - r, r - 0.89));
    float lit = exp(-trail * 3.0);
    vec3 tickCol = mix(vec3(0.42, 0.47, 0.56), mix(vec3(0.85, 0.87, 0.91), uAccent, lit), major ? 1.0 : lit);
    col.rgb = mix(col.rgb, tickCol, (1.0 - smoothstep(-px, px, td)) * face);

    float hd = segment(p, -dir(uH) * 0.08, dir(uH) * 0.48) - 0.035;
    float md = segment(p, -dir(uM) * 0.10, dir(uM) * 0.70) - 0.022;
    float sd = segment(p, -dir(uS) * 0.18, dir(uS) * 0.84) - 0.007;

    vec2 sh = vec2(0.015, 0.025);
    float shadow = min(segment(p - sh, vec2(0.0), dir(uH) * 0.48) - 0.035, segment(p - sh, vec2(0.0), dir(uM) * 0.7) - 0.022);
    col.rgb *= 1.0 - 0.35 * (1.0 - smoothstep(-0.02, 0.05, shadow)) * face;

    col.rgb = mix(col.rgb, vec3(0.925, 0.937, 0.957), 1.0 - smoothstep(-px, px, hd));
    col.rgb = mix(col.rgb, vec3(0.847, 0.871, 0.914), 1.0 - smoothstep(-px, px, md));
    col.rgb += uAccent * exp(-max(sd, 0.0) * 60.0) * 0.45 * face;
    col.rgb = mix(col.rgb, uAccent, 1.0 - smoothstep(-px, px, sd));

    float hub = r - 0.045;
    col.rgb = mix(col.rgb, uAccent, 1.0 - smoothstep(-px, px, hub));
    col.rgb = mix(col.rgb, vec3(0.18, 0.2, 0.25), 1.0 - smoothstep(-px, px, r - 0.018));

    /* reaches zero by r = 1: past that the quad's edge would cut it into a square */
    float halo = exp(-max(r - 0.97, 0.0) * 30.0) * (1.0 - face) * 0.25 * (1.0 - smoothstep(0.97, 1.0, r));
    col.rgb = mix(col.rgb, uAccent, halo / max(col.a + halo, 0.001) * (1.0 - col.a));
    col.a = max(col.a, halo);
    OUT = vec4(col.rgb, col.a);
}
