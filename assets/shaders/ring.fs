IN vec2 fragTexCoord;
uniform float uSize;
uniform float uProg;
uniform float uTime;
uniform float uTicks;
uniform float uTickProg;
uniform float uPulse;
uniform vec3 uA;
uniform vec3 uB;

const float TAU = 6.2831853;

void main()
{
    vec2 p = (fragTexCoord - 0.5) * 2.0;
    float px = 2.0 / uSize;
    float r = length(p);
    float a = fract(atan(p.x, -p.y) / TAU);
    float R = 0.86, W = 0.075;

    vec4 col = vec4(0.0);
    float disc = 1.0 - smoothstep(R - W, R - W + 0.25, r);
    col = vec4(vec3(0.16, 0.18, 0.225), 0.55 * (1.0 - smoothstep(R - px, R + px, r)));

    float track = abs(r - R) - W * 0.5;
    col.rgb = mix(col.rgb, vec3(0.26, 0.29, 0.36), 1.0 - smoothstep(-px, px, track));
    col.a = max(col.a, 1.0 - smoothstep(-px, px, track));

    float prog = clamp(uProg, 0.0, 1.0);
    vec2 e = vec2(sin(prog * TAU), -cos(prog * TAU)) * R;
    vec2 s0 = vec2(0.0, -R);
    float arc = a <= prog ? track : min(length(p - e), length(p - s0)) - W * 0.5;
    if (prog <= 0.0005) arc = 1.0;
    float along = a <= prog ? a / max(prog, 0.001) : (length(p - e) < length(p - s0) ? 1.0 : 0.0);
    vec3 grad = mix(uA, uB, along);
    float pulse = 1.0 + uPulse * (0.5 + 0.5 * sin(uTime * 7.0));
    float glow = exp(-max(arc, 0.0) * 28.0) * 0.45 * pulse;
    col.rgb += grad * glow * (1.0 - col.a * 0.5);
    col.a = max(col.a, glow);
    col.rgb = mix(col.rgb, grad, 1.0 - smoothstep(-px, px, arc));

    float head = length(p - e);
    if (prog > 0.0005) {
        col.rgb = mix(col.rgb, vec3(0.93, 0.94, 0.96), 1.0 - smoothstep(W * 0.28 - px, W * 0.28 + px, head));
        float hg = exp(-head * 14.0) * (0.6 + 0.4 * sin(uTime * 3.0));
        col.rgb += uB * hg * 0.6;
        col.a = max(col.a, hg * 0.6);
    }

    if (uTicks > 0.5) {
        float tick = abs(fract(a * 60.0 + 0.5) - 0.5) / 60.0 * TAU * r;
        bool major = abs(fract(a * 12.0 + 0.5) - 0.5) < 0.06;
        float inner = major ? 0.66 : 0.70;
        float td = max(tick - (major ? 0.010 : 0.005), max(inner - r, r - 0.745));
        float behind = fract(uTickProg - a);
        float lit = exp(-behind * 4.0);
        vec3 tc = mix(vec3(0.36, 0.40, 0.48), mix(uA, uB, 0.5), lit);
        col.rgb = mix(col.rgb, tc, 1.0 - smoothstep(-px, px, td));
        col.a = max(col.a, 1.0 - smoothstep(-px, px, td));
    }

    col.rgb += uA * disc * 0.06 * pulse;
    OUT = col;
}
