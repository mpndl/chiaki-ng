// RCAS (Robust Contrast Adaptive Sharpening) for native 1:1 RGB output.
//
// Adapted from the FidelityFX Super Resolution v1.0.2 RCAS pass. Unlike the
// FSR shader, this hook runs on the decoded RGB image at PL_HOOK_RGB (MAIN)
// and is applied only when the user enables sharpening in the stream menu.
//
// The sharpness parameter is updated at runtime without recompiling the shader.

//!PARAM sharpness
//!DESC RCAS sharpness (0.0 = off, 1.0 = maximum)
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.00

//!HOOK MAIN
//!BIND HOOKED
//!DESC RCAS 1:1 sharpening

#define RCAS_LIMIT (0.25 - (1.0 / 16.0))

float rcas_luma(vec3 color)
{
    return dot(color, vec3(0.299, 0.587, 0.114));
}

float rcas_rcp(float a)
{
    float b = uintBitsToFloat(uint(0x7ef19fff) - floatBitsToUint(a));
    return b * (-b * a + 2.0);
}

vec4 hook()
{
    vec4 center = HOOKED_tex(HOOKED_pos);
    if (sharpness <= 0.001)
        return center;

    vec3 b = HOOKED_texOff(vec2( 0.0, -1.0)).rgb;
    vec3 d = HOOKED_texOff(vec2(-1.0,  0.0)).rgb;
    vec3 f = HOOKED_texOff(vec2( 1.0,  0.0)).rgb;
    vec3 h = HOOKED_texOff(vec2( 0.0,  1.0)).rgb;

    float bL = rcas_luma(b);
    float dL = rcas_luma(d);
    float eL = rcas_luma(center.rgb);
    float fL = rcas_luma(f);
    float hL = rcas_luma(h);

    // Min and max of the cross-shaped neighborhood.
    float mn = min(min(bL, dL), min(fL, hL));
    float mx = max(max(bL, dL), max(fL, hL));

    // Peak range and limiters (same formulation as FSR RCAS).
    float hitMin = min(mn, eL) / max(4.0 * mx, 1e-6);
    float hitMax = (1.0 - max(mx, eL)) / min(4.0 * mn - 4.0, -1e-6);
    float lobe = max(-RCAS_LIMIT, min(max(-hitMin, hitMax), 0.0));
    lobe *= exp2(-2.0 * (1.0 - clamp(sharpness, 0.0, 1.0)));

    // Noise detection to reduce sharpening in noisy/flat regions.
    float ringMax = max(max(max(bL, dL), max(eL, fL)), hL);
    float ringMin = min(min(min(bL, dL), min(eL, fL)), hL);
    float nz = abs(0.25 * (bL + dL + fL + hL) - eL);
    nz = clamp(nz * rcas_rcp(max(ringMax - ringMin, 1e-5)), 0.0, 1.0);
    nz = -0.5 * nz + 1.0;
    lobe *= nz;

    // Apply the RCAS kernel to RGB while preserving alpha.
    float rcp = rcas_rcp(4.0 * lobe + 1.0);
    vec3 sharpened = (lobe * (b + d + f + h) + center.rgb) * rcp;
    return vec4(sharpened, center.a);
}
