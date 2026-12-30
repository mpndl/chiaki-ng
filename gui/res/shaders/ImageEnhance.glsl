// High-quality 1:1 image enhancement for decoded RGB video.
//
// Runs as a single MAIN (PL_HOOK_RGB) pass and is applied before RCAS so that
// local contrast and tone shaping are performed on the clean image, without
// sharpening amplification of noise. All four controls are dynamic shader
// parameters, so live slider changes update per frame with no shader recompile.
//
// When all parameters are zero the pass is not attached by the renderer, and
// this shader also returns the source pixel untouched to guarantee exact
// pixel identity.

//!PARAM vibrance
//!DESC Digital vibrance (0.0 = off, 1.0 = maximum)
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.00

//!PARAM shadow_boost
//!DESC Shadow lift for dark tones (0.0 = off, 1.0 = maximum)
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.00

//!PARAM clarity
//!DESC Multi-scale local contrast / dehaze (0.0 = off, 1.0 = maximum)
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.00

//!PARAM highlight_rolloff
//!DESC Highlight shoulder compression (0.0 = off, 1.0 = maximum)
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.00

//!HOOK MAIN
//!BIND HOOKED
//!DESC Image Enhance 1:1 (vibrance, shadows, clarity, highlight rolloff)

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

// Normalized 2D Gaussian weights (sigma = 2.2 texels) for the center tap,
// 4-tap inner cardinal ring at 2.0 * HOOKED_pt, and 4-tap outer staggered
// diagonal ring at (+/-3.5, +/-3.5) * HOOKED_pt (radius ~4.95 texels).
const float GAUSS_CENTER = 0.25224;
const float GAUSS_INNER  = 0.16686;
const float GAUSS_OUTER  = 0.02008;

float enhance_luma(vec3 color)
{
    return dot(color, LUMA);
}

vec4 hook()
{
    vec4 src = HOOKED_tex(HOOKED_pos);
    if (vibrance <= 0.001 && shadow_boost <= 0.001 &&
        clarity <= 0.001 && highlight_rolloff <= 0.001)
        return src;

    vec3 rgb = clamp(src.rgb, 0.0, 1.0);
    float luma = enhance_luma(rgb);
    float luma_out = luma;

    // Multi-scale clarity: smooth two-ring circular 8-tap neighborhood with
    // Gaussian weights. Texture taps are skipped entirely when clarity is off.
    if (clarity > 0.001) {
        float i0 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2( 2.0,  0.0) * HOOKED_pt).rgb);
        float i1 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2(-2.0,  0.0) * HOOKED_pt).rgb);
        float i2 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2( 0.0,  2.0) * HOOKED_pt).rgb);
        float i3 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2( 0.0, -2.0) * HOOKED_pt).rgb);

        float o0 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2( 3.5,  3.5) * HOOKED_pt).rgb);
        float o1 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2(-3.5,  3.5) * HOOKED_pt).rgb);
        float o2 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2( 3.5, -3.5) * HOOKED_pt).rgb);
        float o3 = enhance_luma(HOOKED_tex(HOOKED_pos + vec2(-3.5, -3.5) * HOOKED_pt).rgb);

        float blur_luma = GAUSS_CENTER * luma +
                          GAUSS_INNER * (i0 + i1 + i2 + i3) +
                          GAUSS_OUTER * (o0 + o1 + o2 + o3);

        float ring_min = min(min(min(i0, i1), min(i2, i3)),
                             min(min(o0, o1), min(o2, o3)));
        ring_min = min(ring_min, luma);
        float ring_max = max(max(max(i0, i1), max(i2, i3)),
                             max(max(o0, o1), max(o2, o3)));
        ring_max = max(ring_max, luma);

        float detail = luma - blur_luma;
        // Soft-limit large excursions to avoid halos and sharpening spikes.
        float detail_soft = detail / (1.0 + abs(detail) * 6.0);
        // Concentrate local contrast in midtones; protect deep shadows and
        // bright specular/sky regions from halo amplification.
        float mid_weight = smoothstep(0.02, 0.18, luma) *
                           (1.0 - smoothstep(0.72, 0.96, luma));
        // Strong edges (HUD text, sky silhouettes) get reduced clarity boost.
        float local_range = ring_max - ring_min;
        float edge_guard = 1.0 - 0.60 * smoothstep(0.15, 0.55, local_range);

        luma_out += clarity * 1.25 * mid_weight * edge_guard * detail_soft;
    }

    // Shadow boost: masked toe lift active only in dark tones, tapering to
    // exactly zero by luma 0.55 so midtones and skies remain untouched. The
    // near-black ramp keeps true black from becoming milky grey.
    if (shadow_boost > 0.001) {
        float shadow_mask = smoothstep(0.0, 0.025, luma) *
                            (1.0 - smoothstep(0.28, 0.55, luma));
        luma_out += shadow_boost * shadow_mask * 0.20 * (1.0 - luma);
    }

    // Highlight roll-off: smooth shoulder above luma 0.60. The rational curve
    // is C1-continuous at the knee and compresses bright peaks instead of
    // clipping them flat.
    if (highlight_rolloff > 0.001 && luma_out > 0.60) {
        float shoulder_t = (luma_out - 0.60) / 0.40;
        float rolled = shoulder_t / (1.0 + 0.85 * highlight_rolloff * shoulder_t);
        luma_out = 0.60 + 0.40 * rolled;
    }

    // Preserve color ratios across all luminance adjustments.
    vec3 adjusted = clamp(rgb * (luma_out / max(luma, 1e-4)), 0.0, 1.0);

    // Digital vibrance: boost muted colors strongly while tapering off as
    // saturation rises, with extra protection for warm reds/oranges/skin.
    if (vibrance > 0.001) {
        float max_c = max(adjusted.r, max(adjusted.g, adjusted.b));
        float min_c = min(adjusted.r, min(adjusted.g, adjusted.b));
        float sat = clamp(max_c - min_c, 0.0, 1.0);
        float luma2 = enhance_luma(adjusted);

        float muted_weight = pow(1.0 - sat, 1.35);
        float warmth = clamp((adjusted.r - adjusted.b) / max(max_c, 1e-4), 0.0, 1.0);
        float skin_guard = 1.0 - 0.65 * smoothstep(0.12, 0.50, warmth) *
                                   smoothstep(0.05, 0.35, sat);
        float amount = vibrance * 0.85 * muted_weight * skin_guard;
        vec3 chroma = adjusted - vec3(luma2);
        adjusted = clamp(adjusted + chroma * amount, 0.0, 1.0);
    }

    return vec4(adjusted, src.a);
}
