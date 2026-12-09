#version 450
#extension GL_GOOGLE_include_directive : require
#include "hash.glsl"   // d3dhash
// b3gfx night mode's light fixtures (nightlights, docs/remaster-features.md §17.2; night only, a remaster feature off by
// default): a track draw tagged DrawItem::night_emissive (a tunnel's lamp strips and panels, by texture name) drawn once
// more after the grade and the night sky over mesh.vert, depth GEQUAL against its own first draw (reverse-Z), not
// written. Only its bright texels (brightest channel above ~0.6, so coloured neon counts) take their pre-grade colour back (`src`, the copy night.frag
// grades; x `a.x`), alpha-blended over the frame (RGB only), so the tube glows and reaches the bloom while the lamp's
// housing and the ceiling around it stay as graded.
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_color;
layout(location = 2) in vec3 v_normal;
layout(location = 5) in vec3 v_wpos;   // the world position (mesh.vert), for the windows' hash (round 3)
layout(location = 0) out vec4 out_color;
layout(set = 2, binding = 0) uniform sampler2D tex;   // the draw's texture
layout(set = 2, binding = 1) uniform sampler2D src;   // the pre-grade frame (single-sample)
// nightlights4: the windows set by hand (the lights files' cells lines): a hash table (b3night::window_key) of keys and
// their states, RGBA8 (r: 1 dark, 2 lit)
layout(set = 2, binding = 2) uniform sampler2D win_keys;
layout(set = 2, binding = 3) uniform sampler2D win_vals;
// nightlights6: the windows drawn by hand, two RGBA8 texels per rectangle (u0, v0 then u1, v1: 16-bit, high byte first)
layout(set = 2, binding = 4) uniform sampler2D win_rects;
layout(set = 3, binding = 0) uniform EmissiveUniforms {
    vec4 a;   // x: the glow's gain over the pre-grade colour, y / z: the luminance ramp (from, to), w: the alpha test's reference (0: none;
              // -1: an alpha-blended draw, its texels' alpha their coverage; 2 + TEST_1: a track draw's GS alpha test, reflectfix)
    vec4 b;   // rgb: a tint over the glow, w: its opacity (nightfix: a front-lit billboard, its floodlights' warm wash
              // over part of the grade; 1, 1, 1, 1 for the fixtures and backlit panels)
    vec4 c;   // round 3: x the mode (4 windows, 5 shop front, 6 neon / LED, 7 retro-reflective, 10 a road-closure board
              // (arrowglow), else the above), y the
              // texture's mean light, zw its windows' grid (columns, rows per repeat)
    vec4 d;   // round 3b: xyz the camera (the retro-reflective signs: bright when the headlights -- by the camera -- face them);
              // xboxglow (§35.5): w 1 the texture's alpha is its glow mask (modes 1, 8), 2 that and by day the Xbox look
              // (the masked texels self-lit at the texel's colour, opaque), 3 the Xbox look on the bright texels (no mask)
    // nightlights4 (windows): e: x the lit share (the game's 0.42), y the level (x1), z the pattern's seed (0: the
    // game's own), w the tint (0 the game's mix, 1 warm, 2 neutral, 3 cool, 4 wtint.rgb); wtint.w the draw's window id
    // in the table (0: none); wtab: x the table's slots (0: none), y its width
    vec4 e;
    vec4 wtint;
    vec4 wtab;
    vec4 wrect;   // nightlights6: x the draw's texture's block in the rectangles' table, y its rectangles (windows and
                  // signs; 0: none, the grid), z the table's width, w its windows (the signs follow); wtab.z the signs' level
};
// nightlights6: the rectangles' table (b3night::WindowTable): a texel's two 16-bit values
ivec2 wr_pair(int k) {
    int w = int(wrect.z + 0.5);
    ivec4 p = ivec4(texelFetch(win_rects, ivec2(k % w, k / w), 0) * 255.0 + 0.5);
    return ivec2(p.x * 256 + p.y, p.z * 256 + p.w);
}
// rectangle i of the draw's block (its grid g x g): (u0, v0, u1, v1); its shape (0 rectangle, 1 ellipse, 2 arch) in u0's
// low 2 bits
// (nightwin2: v1's low bit: a lamp head's rect, set in rect_lamp for the rectangle rect_hit picks)
bool rect_lamp = false;
// (beamface: v0's low 2 bits, a beam head's faces -- 1 those turned up, 2 down, 0 every one -- set in rect_face)
int rect_face = 0;
vec4 win_rect(int i, int g, out int shape, out bool lamp, out int face) {
    int b = int(wrect.x + 0.5) + 1 + 4 * g * g + 2 * i;
    ivec2 p = wr_pair(b), q = wr_pair(b + 1);
    shape = p.x & 3;
    lamp = (q.y & 1) != 0;
    face = p.y & 3;
    return vec4(float(p.x & ~3), float(p.y & ~3), float(q.x & ~1), float(q.y & ~1)) / 65535.0;
}
// how much of the pixel at fu (the texture's square) is inside rectangle r of that shape: 0 outside, 1 inside, the edge
// anti-aliased over the pixel's footprint (uvw: fwidth of the UV; ts: the texture's size -- ellipses and arches round in
// texels, not in UV)
float shape_cover(vec2 fu, vec4 r, int shape, vec2 uvw, vec2 ts) {
    float box = min(min(fu.x - r.x, r.z - fu.x) / uvw.x, min(fu.y - r.y, r.w - fu.y) / uvw.y) + 0.5;
    if (shape == 0) return clamp(box, 0.0, 1.0);
    vec2 fw = max(uvw * ts, vec2(1e-4));   // (the pixel in texels)
    float px = max(fw.x, fw.y);
    vec2 hr = 0.5 * (r.zw - r.xy) * ts;   // (the half sizes in texels)
    if (shape == 1) {
        vec2 p = (fu - 0.5 * (r.xy + r.zw)) * ts / max(hr, vec2(1e-4));
        float d = (1.0 - length(p)) * min(hr.x, hr.y);
        return clamp(d / px + 0.5, 0.0, 1.0);
    }
    // the arch: a rectangle whose top is a half circle as wide as it (above its centre line)
    float rad = hr.x;
    vec2 c = vec2(0.5 * (r.x + r.z), r.y + rad / ts.y);
    if (fu.y >= c.y) return clamp(box, 0.0, 1.0);
    float d = rad - length((fu - c) * ts);
    return clamp(min(d / px + 0.5, box), 0.0, 1.0);
}
// the rectangle numbered lo .. hi - 1 the pixel is in (its cell's list): its number (-1: none), the rectangle and how
// much of the pixel it covers. Where rectangles overlap (drawn by hand a little over each other, a stray copy), the one
// whose centre is nearest -- the pane the pixel belongs to: the first one listed cut its neighbour's pane into strips
// (the owner's report)
int rect_hit(vec2 fu, vec2 uvw, vec2 ts, int lo, int hi, bool signs, out vec4 R, out float rcov) {
    R = vec4(0.0);
    rcov = 0.0;
    // (the owner's pick, the mask bake: the texture's pane grid -- its cell holds the four windows, or signs, reaching
    //  into it; b3night::add_window_rects)
    int base = int(wrect.x + 0.5);
    int g = max(wr_pair(base).x, 1);
    ivec2 cell = clamp(ivec2(fu * float(g)), ivec2(0), ivec2(g - 1));
    int at = base + 1 + (signs ? 2 * g * g : 0) + 2 * (cell.y * g + cell.x);   // (the signs' grid follows the windows')
    ivec4 ids = ivec4(wr_pair(at), wr_pair(at + 1));   // (its four panes: 0 none, else the number + 1)
    int best = -1;
    float bestd = 0.0;
    for (int j = 0; j < 4; ++j) {
        int i = ids[j] - 1;
        if (i < lo || i >= hi) continue;
        int shape, face;
        bool lamp;
        vec4 r = win_rect(i, g, shape, lamp, face);
        if (fu.x < r.x || fu.x >= r.z || fu.y < r.y || fu.y >= r.w) continue;
        float c = shape_cover(fu, r, shape, uvw, ts);
        if (c <= 0.0) continue;
        float dn = length((fu - 0.5 * (r.xy + r.zw)) * ts);   // (in texels: an overlap split straight, halfway)
        if (best < 0 || dn < bestd) { best = i; bestd = dn; R = r; rcov = c; rect_lamp = lamp; rect_face = face; }
    }
    return best;
}
// (b3night::window_key: the same steps)
uint wmix(uint h, uint v) { return h ^ (v + 0x9e3779b9u + (h << 6) + (h >> 2)); }
uint window_key(uint win, ivec3 b, uint face, ivec2 c) {
    uint h = 0x2545F491u;
    h = wmix(h, win); h = wmix(h, uint(b.x)); h = wmix(h, uint(b.y)); h = wmix(h, uint(b.z));
    h = wmix(h, face); h = wmix(h, uint(c.x)); h = wmix(h, uint(c.y));
    h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16;
    return h == 0u ? 1u : h;
}
// the state set by hand for a window (0 none, 1 dark, 2 lit)
int window_state(uint key) {
    int slots = int(wtab.x + 0.5), w = int(wtab.y + 0.5);
    for (int p = 0; p < 16; ++p) {
        int s = int((key + uint(p)) & uint(slots - 1));
        ivec2 at = ivec2(s % w, s / w);
        uvec4 k = uvec4(texelFetch(win_keys, at, 0) * 255.0 + 0.5);
        uint kk = k.r | (k.g << 8) | (k.b << 16) | (k.a << 24);
        if (kk == 0u) return 0;
        if (kk == key) return int(texelFetch(win_vals, at, 0).r * 255.0 + 0.5);
    }
    return 0;
}
vec3 hash3(vec3 cell) { return hash3i(cell); }
// nightwin3: the world place of texture coordinate `at` on this pixel's surface (the UV to world map from the pixel's
// derivatives; a surface seen edge-on, no map: the pixel's own place)
vec3 win_centre(vec2 at, vec3 dpx, vec3 dpy, vec2 dux, vec2 duy, float udet) {
    if (abs(udet) < 1e-14) return v_wpos;
    vec2 d = at - v_uv;
    float a = (d.x * duy.y - d.y * duy.x) / udet, b = (dux.x * d.y - dux.y * d.x) / udet;
    return v_wpos + a * dpx + b * dpy;
}   // d3dhash: an integer cell (hash.glsl)
void main() {
    vec4 t = texture(tex, v_uv);
    // beamface: the face's normal, turned to the camera (d.xyz), from the position's derivatives (before any discard)
    vec3 cam_n = cross(dFdx(v_wpos), dFdy(v_wpos));
    cam_n = dot(cam_n, cam_n) > 1e-20 ? normalize(cam_n) : vec3(0.0);
    if (dot(cam_n, d.xyz - v_wpos) < 0.0) cam_n = -cam_n;
    // (an alpha-tested draw's discarded texels are below the mask's ramp too: k would be 0 there, so the order is harmless)
    if (a.w > 0.0 && a.w < 2.0 && t.a < a.w) discard;
    if (a.w >= 2.0) {   // reflectfix: a track draw's GS alpha test (TEST_1 = a.w - 2), as mesh.frag runs it -- a round road
                        // sign's transparent corners showed the day frame in its square (reflect), and every mode alike
        uint test = uint(a.w - 2.0 + 0.5);
        float ga = floor(t.a * 128.0 * v_color.a);
        uint atst = (test >> 1) & 7u;
        float aref = float((test >> 4) & 0xFFu);
        bool pass = atst == 1u || (atst == 2u && ga < aref) || (atst == 3u && ga <= aref) || (atst == 4u && ga == aref) ||
                    (atst == 5u && ga >= aref) || (atst == 6u && ga > aref) || (atst == 7u && ga != aref);
        if (!pass) discard;
    }
    // an alpha-blended draw's see-through texels: as little glow as they cover (the pre-grade frame copied there would
    // show the day through a cut-out board -- the chevrons by Chicago's scaffolding at night); other draws' alpha is not
    // coverage (an opaque poster's), their glow whole
    float cov = a.w < 0.0 ? t.a : 1.0;
    int mode = int(c.x + 0.5);
    // nightlights6: a sign drawn on the texture (by hand): its texels self-lit at their day colour, always on, the
    // edges anti-aliased; a draw of signs only (mode 9): nothing else of it lit
    int nall = int(wrect.y + 0.5), nwin = int(wrect.w + 0.5);
    vec2 suvw = max(fwidth(v_uv), vec2(1e-6));
    vec2 tsz = vec2(textureSize(tex, 0));
    if (nall > nwin && mode != 8) {
        vec4 SR;
        float scov;
        // lampsign: a lamp head's square lights only where a head's faces are (b3night::kHeadCell (0.25 m) cubes keyed as
        // window_key(kHeadWin, cube, 0, 0, 0) = kHeadState); elsewhere (a speed sign sharing the texture) the draw goes on
        // as if unmarked
        bool hit6 = rect_hit(v_uv - floor(v_uv), suvw, tsz, nwin, nall, true, SR, scov) >= 0;
        // (painttube: a painted square's cells are state 4 -- b3night::kHeadPaintedState -- drawn as the painted tube below)
        // (a fixture's 0.25 m cell first; else the painted cells, 0.5 m apart -- b3night::kPaintCell -- keyed with face 1)
        int hst = 3;
        if (hit6 && rect_lamp && wtab.x > 0.0) {
            hst = window_state(window_key(0xFFFFFFu, ivec3(floor(v_wpos / 0.25)), 0u, ivec2(0)));
            if (hst != 3) hst = window_state(window_key(0xFFFFFFu, ivec3(floor(v_wpos / 0.5)), 1u, ivec2(0)));
            if (hst != 3 && hst != 4) hit6 = false;
        }
        if (hit6 && rect_lamp && rect_face != 0 && (rect_face == 1 ? cam_n.y < 0.3 : cam_n.y > -0.3)) hit6 = false;   // (beamface)
        if (hit6) {
            if (rect_lamp && hst == 4) {
                // painttube (b3night::kHeadPaintedState, the owner's AS/C2 car park tubes): a lamp painted on a larger face
                // -- a tube stretched over a ceiling -- glows as the drawn square, evenly: not by the stretched texels'
                // light (an HD pack's noisy texels made it a blotchy blob), in the head's colour as the fixtures' (its
                // lampcolour halfway to a warm white) at 0.6 of it (over the lit ceiling: no clip to a burnt-out yellow-white)
                vec3 hot = mix(wtint.rgb, vec3(1.0, 0.9, 0.75), 0.5);
                out_color = vec4(hot * 0.6 * wtab.z, scov * cov);
                return;
            }
            if (rect_lamp) {
                // nightwin2 (the owner's ask): a lamp head marked on its texture glows as a lit lamp -- its lampcolour=
                // (wtint.rgb) over the texture's own detail, a little over white, so the bloom softens it; no ball
                // (lampsign4: the bloom cuts each channel alike (post.frag bright: min(v, 1) - threshold), so a warm colour
                // near 1 leaves its red alone over the cut -- a red halo: the head glows its colour halfway to a warm white
                // (the default lamp's, whose halo is orange); the light it casts keeps the colour)
                float ld = dot(t.rgb, vec3(0.299, 0.587, 0.114));
                vec3 hot = mix(wtint.rgb, vec3(1.0, 0.9, 0.75), 0.5);
                out_color = vec4(hot * (0.55 + 0.6 * clamp(ld * 1.6, 0.0, 1.0)) * wtab.z, scov * cov);
                return;
            }
            out_color = vec4(texelFetch(src, ivec2(gl_FragCoord.xy), 0).rgb * wtab.z, scov * cov);
            return;
        }
    }
    if (mode == 9) discard;
    // xboxglow (§35.5): the glow mask (the texture's alpha over the lamp's lit part) and the Xbox look
    bool masked = d.w > 0.5 && d.w < 2.5, xbox = d.w > 1.5;
    if (mode == 8) {   // TUNNEL LIGHTS by day (§35.4): the fitting's bright texels above white (the frame is HDR: 0.5 is
                       // white on screen), blended at 85 % over the prelit draw, so the tube reads as lit and the bloom glows.
                       // xboxglow: the masked texels; the Xbox look draws them self-lit at a.x (View kXboxGlowGain, 1.5)
                       // x the texel's own colour (not the tunnel's prelight: a white tube 1.4, well over the route's bloom
                       // threshold 0.65-0.75), opaque, and the frame's bloom makes the glow
        float mx8 = max(t.r, max(t.g, t.b));
        float k8 = masked ? smoothstep(0.3, 0.7, t.a) : smoothstep(0.5, 0.75, mx8);
        if (k8 <= 1e-3) discard;
        out_color = xbox ? vec4(t.rgb * a.x, k8) : vec4(t.rgb * 0.85 * a.x, k8 * 0.8);
        return;
    }
    if (mode == 6) {   // neon / LED: the lit tubes or dots (the brightest channel above ~0.35) saturated and bright, so the
                       // bloom makes the coloured halo; the board or wall behind them stays as graded
        float mx = max(t.r, max(t.g, t.b));
        float k6 = smoothstep(0.3, 0.6, mx) * cov;
        if (k6 <= 1e-3) discard;
        vec3 s6 = texelFetch(src, ivec2(gl_FragCoord.xy), 0).rgb;
        float l6 = dot(s6, vec3(0.299, 0.587, 0.114));
        out_color = vec4(max(mix(vec3(l6), s6, 1.35), vec3(0.0)) * 1.3, k6);
        return;
    }
    if (mode == 10) {   // arrowglow (ROAD ARROWS AT NIGHT, b3night::kRoadBoardMode): a road-closure board (STATIC +0x28, drawn
                        // after the fog, alpha-blended: the bulbs' colour in RGB, how lit each is in alpha) self-lit -- its texels'
                        // own colour as the day draws it (texture x vertex colour, mesh.frag's) at the texel's alpha: the lit
                        // bulbs as bright as by day, the unlit ones as dim; no day frame read (the pre-grade copy under a faint
                        // bulb is mostly the lit road behind it). arrowtone (the owner's: a row of boards bloomed into one wall
                        // of fire): saturated as the neon (x 1.35) but at 0.85 of the day colour, not 1.3, and its brightest channel held at 1.05 x the bloom's threshold,
                        // the colour scaled with it (wtab.w: 0.97 x it; 0: no bloom, no cap) -- a lit bulb just reaches the bloom, a little halo of its
                        // own, and the many boards together do not blow out
        float a10 = clamp(t.a * v_color.a, 0.0, 1.0);
        if (a10 <= 1e-3) discard;
        vec3 c10 = min(t.rgb * v_color.rgb, vec3(1.0));
        c10 = max(mix(vec3(dot(c10, vec3(0.299, 0.587, 0.114))), c10, 1.35), vec3(0.0)) * 0.85;   // (the neon's amber, dimmer)
        if (wtab.w > 0.0) c10 *= min(1.0, wtab.w * (1.05 / 0.97) / max(max(c10.r, c10.g), max(c10.b, 1e-4)));   // (its hue kept)
        out_color = vec4(c10, a10);
        return;
    }
    if (mode == 7) {   // retro-reflective: its pre-grade colour, bright when it faces the camera (and the car's headlights
                       // just ahead of it) within the beams' reach, a faint base otherwise
        vec3 n7 = cross(dFdx(v_wpos), dFdy(v_wpos));
        vec3 v7 = d.xyz - v_wpos;
        float dist = length(v7);
        float face = abs(dot(normalize(n7 + vec3(1e-9)), v7 / max(dist, 1e-3)));
        float boost = face * face * face * (1.0 - smoothstep(35.0, 90.0, dist));
        vec3 s7 = texelFetch(src, ivec2(gl_FragCoord.xy), 0).rgb;
        out_color = vec4(s7 * (0.5 + 0.9 * boost), (0.35 + 0.6 * boost) * cov);
        return;
    }
    if (mode == 4 || mode == 5) {
        // nightlights4: the face's facing from the surface itself (before any discard: derivatives), turned to the eye
        vec3 fn = cross(dFdx(v_wpos), dFdy(v_wpos));
        if (dot(fn, d.xyz - v_wpos) < 0.0) fn = -fn;
        vec2 uvw = max(fwidth(v_uv), vec2(1e-6));   // (nightlights6: the rectangles' edges, before any discard)
        // nightwin3 (the owner's: a window half lit, half dark): a window's 25 m block from its own centre, not each
        // pixel's -- one straddling a block's edge was two windows to the hash. The world place of a UV a little away,
        // from the surface's derivatives (before any discard)
        vec3 dpx = dFdx(v_wpos), dpy = dFdy(v_wpos);
        vec2 dux = dFdx(v_uv), duy = dFdy(v_uv);
        float udet = dux.x * duy.y - dux.y * duy.x;
        if (mode == 4 && nwin > 0) {
            // nightlights6: the windows drawn by hand. The texel's place in its repeat of the texture; the rectangle it is
            // in is the window (none: the wall, nothing lit); the window lights evenly over its rectangle, the edges
            // anti-aliased, with a little of the texture's own shading kept (curtains, frames)
            vec2 rep = floor(v_uv), fu = v_uv - rep;
            vec4 R;
            float rcov;
            int hit = rect_hit(fu, uvw, tsz, 0, nwin, false, R, rcov);
            if (hit < 0) discard;
            // (b3night::rect_cell: the first 64 as before, the rest in rows 4096 apart)
            ivec2 cell = ivec2(int(rep.x) * 64 + (hit & 63), int(rep.y) + (hit >> 6) * 4096);
            vec3 wblk = floor(win_centre(rep + 0.5 * (R.xy + R.zw), dpx, dpy, dux, duy, udet) / 25.0);
            vec3 hr = hash3(vec3(vec2(cell), 0.0) + wblk * vec3(17.0, 31.0, 7.0) + vec3(e.z * 101.0, e.z * 53.0, 0.0));
            int st = 0;
            if (wtab.x > 0.0 && wtint.w > 0.0) {
                uint face = abs(fn.x) > abs(fn.z) ? (fn.x > 0.0 ? 1u : 3u) : (fn.z > 0.0 ? 0u : 2u);
                st = window_state(window_key(uint(wtint.w + 0.5), ivec3(wblk), face, cell));
            }
            if (st == 1 || (st == 0 && hr.x > e.x)) discard;
            int tr = int(e.w + 0.5);
            vec3 tintr = tr == 1 ? vec3(1.0, 0.72, 0.4) : tr == 2 ? vec3(1.0, 0.9, 0.72) : tr == 3 ? vec3(0.74, 0.86, 1.0) : tr == 4 ? wtint.rgb
                       : hr.z < 0.1 ? vec3(0.55, 0.68, 1.0)   // (nightwin2: a few rooms dim and blue -- a screen's light)
                       : hr.y < 0.5 ? vec3(1.0, 0.72, 0.4) : hr.y < 0.82 ? vec3(1.0, 0.9, 0.72) : vec3(0.78, 0.9, 1.0);
            // nightwin2 (the owner's ask: his windows lit from inside, not flat squares): the pane's own detail -- frames,
            // blinds, curtains: the texel against the pane's mean, read from a mip as wide as the pane -- shapes the
            // light, with a little of its colour (a curtain's hue); the glow strongest mid-pane, softer toward its edges
            // (a room lit inside, seen through the glass); each window's level wider apart (dimmer and brighter rooms)
            const vec3 lw = vec3(0.299, 0.587, 0.114);
            vec2 psz = (R.zw - R.xy) * tsz;
            float plod = clamp(log2(max(max(psz.x, psz.y), 1.0)), 0.0, float(textureQueryLevels(tex) - 1));
            float lm = max(dot(textureLod(tex, rep + 0.5 * (R.xy + R.zw), plod).rgb, lw), 0.03);
            float det = clamp(pow(dot(t.rgb, lw) / lm, 0.85), 0.3, 1.6);
            vec2 lp = clamp((fu - R.xy) / max(R.zw - R.xy, vec2(1e-5)), 0.0, 1.0);
            vec2 ed = min(lp, 1.0 - lp);   // (0 at an edge, 0.5 mid-pane)
            float fall = mix(0.7, 1.0, smoothstep(0.0, 0.32, min(ed.x, ed.y)));
            vec3 hue = t.rgb / max(max(t.r, max(t.g, t.b)), 0.04);
            float lvl = (hr.z < 0.1 ? 0.15 : 0.28 + 0.34 * hr.z) * det * fall * e.y;
            vec3 wl = tintr * mix(vec3(1.0), hue, 0.3) * lvl;
            if (wtab.w > 0.0) wl *= min(1.0, wtab.w / max(max(wl.r, max(wl.g, wl.b)), 1e-4));   // (nightlights6: under the bloom's threshold, hue kept)
            out_color = vec4(wl, 0.95 * rcov);
            return;
        }
        // the glass: texels darker than their surroundings (the texture's local average at a mip about one window cell
        // wide: a pane in its wall; a uniform wall is never glass), and darker than the texture's mean light (c.y)
        vec2 ts = vec2(textureSize(tex, 0));
        float lodc = min(log2(max(max(ts.x / c.z, ts.y / c.w), 2.0)) + 0.5, float(textureQueryLevels(tex)) - 2.0);
        // (the glass test on the darkest of five samples a coarse texel apart, two levels below the cell: a reflective
        // pane's bright streaks count as glass too, so a lit pane lights whole; its frame, wider than them, stays wall)
        float lg = max(lodc - 2.0, 0.0);
        vec2 ofs = exp2(lg) / ts;
        float l0 = 1e9;
        for (int k = 0; k < 5; ++k) {
            vec2 o = k == 0 ? vec2(0.0) : k == 1 ? vec2(ofs.x, 0.0) : k == 2 ? vec2(-ofs.x, 0.0) : k == 3 ? vec2(0.0, ofs.y) : vec2(0.0, -ofs.y);
            l0 = min(l0, dot(textureLod(tex, v_uv + o, lg).rgb, vec3(0.299, 0.587, 0.114)));
        }
        float la = dot(textureLod(tex, v_uv, lodc).rgb, vec3(0.299, 0.587, 0.114));
        float rel = max(l0 / max(la, 0.03), l0 / max(c.y * 1.15, 0.04));
        float glass = 1.0 - smoothstep(0.55, 0.85, rel);
        vec3 src = texelFetch(src, ivec2(gl_FragCoord.xy), 0).rgb;
        if (mode == 5) {   // a shop front: its window bright and warm, the rest a warm wash
            vec3 warm = vec3(1.0, 0.8, 0.55);
            // the window: a warm interior light and part of the texture's detail (not the texel's full daytime colour: a
            // dark stone the test takes for glass then glows dimly, not as a lit panel); the wall: 30 % of the way back
            vec3 rgb = mix(src * vec3(1.0, 0.92, 0.8) * 0.9, warm * 0.3 + src * 0.18, glass);
            out_color = vec4(rgb, mix(0.25, 0.85, glass) * cov);   // (reflectfix: a blended draw's see-through texels)
            return;
        }
        if (glass <= 0.02) discard;
        // the window: its cell of the texture's grid in this repeat, and the building (25 m blocks of the world)
        vec2 g = v_uv * c.zw;
        vec3 gblk = floor(win_centre((floor(g) + 0.5) / c.zw, dpx, dpy, dux, duy, udet) / 25.0);   // (nightwin3)
        // (nightlights4: e.z, a seed, another choice of windows; 0: the game's own, exactly)
        vec3 h = hash3(vec3(floor(g), 0.0) + gblk * vec3(17.0, 31.0, 7.0) + vec3(e.z * 101.0, e.z * 53.0, 0.0));
        int state = 0;   // nightlights4: a window set by hand
        if (wtab.x > 0.0 && wtint.w > 0.0) {
            uint face = abs(fn.x) > abs(fn.z) ? (fn.x > 0.0 ? 1u : 3u) : (fn.z > 0.0 ? 0u : 2u);
            state = window_state(window_key(uint(wtint.w + 0.5), ivec3(gblk), face, ivec2(floor(g))));
        }
        if (state == 1 || (state == 0 && h.x > e.x)) discard;   // ~42 % of the windows lit (e.x: the files' share)
        int tm = int(e.w + 0.5);
        vec3 tint = tm == 1 ? vec3(1.0, 0.78, 0.48) : tm == 2 ? vec3(1.0, 0.92, 0.76) : tm == 3 ? vec3(0.74, 0.86, 1.0) : tm == 4 ? wtint.rgb
                  : h.y < 0.45 ? vec3(1.0, 0.78, 0.48) : h.y < 0.8 ? vec3(1.0, 0.92, 0.76) : vec3(0.74, 0.86, 1.0);
        float level = (0.26 + 0.22 * h.z) * (0.75 + 0.5 * clamp(rel, 0.0, 1.0)) * e.y;
        vec3 wg = tint * level;
        if (wtab.w > 0.0) wg *= min(1.0, wtab.w / max(max(wg.r, max(wg.g, wg.b)), 1e-4));   // (nightlights6: under the bloom's threshold, hue kept)
        out_color = vec4(wg, glass * 0.95 * cov);
        return;
    }
    // the brightest channel, not the luminance: a coloured neon tube (a saturated red or blue) is as lit as a white one
    float l = max(t.r, max(t.g, t.b));
    float k = mode == 1 && masked ? smoothstep(0.3, 0.7, t.a) : smoothstep(a.y, a.z, l) * cov;   // (xboxglow: a fixture's mask)
    if (k <= 1e-3) discard;
    // (nightlights6: a whole-texture sign, the panel kind, at its sign level)
    out_color = vec4(texelFetch(src, ivec2(gl_FragCoord.xy), 0).rgb * a.x * b.rgb * (mode == 2 ? wtab.z : 1.0), k * b.w);
}
