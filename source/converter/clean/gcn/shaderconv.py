import argparse
import collections
import glob
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import rdna_dis
import tex_prov
from rdna_names import name as opname

OUT = os.path.join(HERE, "..", "out")
DXC = r"C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\dxc.exe"

PRELUDE = r"""
cbuffer Dispatch : register(b0) {
    uint g_chunk_table;
    uint g_gbase_lo;
    uint g_gbase_hi;
    uint g_nchunks;
    uint g_res_table;
    uint g_res_mask;
    uint g_miss;
    uint g_miss_cap;
    uint g_null_srv;
    uint g_null_uav;
    uint g_null_samp;
    uint g_samp_table;
    uint g_samp_mask;
    uint g_null_mem;
    uint g_dirty;
    uint g_lines;
    uint4 g_ud4[4];
    uint4 g_limit;
    uint g_pre;
    uint g_pre_off;
};
uint f2h(float x, bool rtz) {
    uint u = asuint(x), s = (u >> 16) & 0x8000u, a = u & 0x7fffffffu;
    if (a > 0x7f800000u) return s | 0x7e00u | ((a >> 13) & 0x3ffu);
    if (a == 0x7f800000u) return s | 0x7c00u;
    if (a < 0x00800000u) return s;
    int e = (int)(a >> 23) - 112;
    if (e >= 31) return s | (rtz ? 0x7bffu : 0x7c00u);
    uint m = (a & 0x7fffffu) | 0x800000u;
    uint sh = e > 0 ? 13u : (uint)(14 - e);
    if (sh > 24u) return s;
    uint kept = m >> sh, d = m & ((1u << sh) - 1u), half = 1u << (sh - 1u);
    uint h = e > 0 ? (((uint)e << 10) | (kept & 0x3ffu)) : kept;
    if (!rtz && (d > half || (d == half && (h & 1u)))) h += 1u;
    return s | h;
}
float fract_f32(float x) { float f = frac(x); return isnan(f) ? f : min(f, asfloat(0x3f7fffffu)); }
float med3_f32(float a, float b, float c) {
    if (isnan(a) || isnan(b) || isnan(c)) return min(min(a, b), c);
    return max(min(a, b), min(max(a, b), c));
}
uint bfe_i32(uint a, uint o, uint w) {
    if (w == 0u) return 0u;
    if (o + w >= 32u) return (uint)((int)a >> o);
    return (uint)((int)(a << (32u - o - w)) >> (32u - w));
}
uint hmix(uint h, uint x) { return (h ^ x) * 16777619u; }
uint hmix2(uint h, uint x) { h += x * 0x85ebca6bu; return (h << 13 | h >> 19) * 5u + 0xe6546b64u; }
uint4 hkey_b(uint4 b, uint usage) { if ((usage & 0x20u) == 0u) { b.y &= ~0x02000000u; b.z &= ~0xFFu; } return b; }
uint table_slot(uint h1, uint h2) {
    uint h = h1 ^ h2; h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16; return h;
}
uint2 table_lookup(uint tbl, uint mask, uint4 a, uint4 b, uint usage, out bool hit) {
    uint h1 = 2166136261u, h2 = 0x9e3779b9u;
    [unroll] for (uint k = 0; k < 4; ++k) { h1 = hmix(h1, a[k]); h2 = hmix2(h2, a[k]); }
    { uint4 hb = hkey_b(b, usage); [unroll] for (uint k2 = 0; k2 < 4; ++k2) { h1 = hmix(h1, hb[k2]); h2 = hmix2(h2, hb[k2]); } }
    h1 = hmix(h1, usage); h2 = hmix2(h2, usage);
    hit = false;
    if (tbl != 0) {
        ByteAddressBuffer t = ResourceDescriptorHeap[tbl];
        uint ts = table_slot(h1, h2);
        for (uint p = 0; p < 8; ++p) {
            uint4 e = t.Load4(((ts + p) & mask) * 16);
            if (e.x == h1 && e.y == h2) { hit = true; return e.zw; }
            if (e.x == 0 && e.y == 0) break;
        }
    }
    RWByteAddressBuffer m = ResourceDescriptorHeap[g_miss];
    if (WaveIsFirstLane() && m.Load(0) < g_miss_cap) {
        uint n; m.InterlockedAdd(0, 1, n);
        if (n < g_miss_cap) {
            uint o = 16 + n * 48;
            m.Store4(o, a); m.Store4(o + 16, b); m.Store4(o + 32, uint4(usage, h1, h2, 0));
        }
    }
    return uint2(0, 0);
}
uint2 res_lookup(uint4 a, uint4 b, uint usage) {
    bool hit; uint2 r = table_lookup(g_res_table, g_res_mask, a, b, usage, hit);
    if (!hit) r = uint2(((usage & 0x10) ? g_null_uav : g_null_srv) + (usage & 7) * 3, 0);
    return r;
}
uint2 pre_res(uint k, uint4 a, uint4 b, uint usage) {
    if (g_pre != 0) {
        ByteAddressBuffer p = ResourceDescriptorHeap[g_pre];
        uint4 e = p.Load4(g_pre_off + k * 16);
        uint h1 = 2166136261u, h2 = 0x9e3779b9u;
        [unroll] for (uint i = 0; i < 4; ++i) { h1 = hmix(h1, a[i]); h2 = hmix2(h2, a[i]); }
        { uint4 hb = hkey_b(b, usage); [unroll] for (uint j = 0; j < 4; ++j) { h1 = hmix(h1, hb[j]); h2 = hmix2(h2, hb[j]); } }
        h1 = hmix(h1, usage); h2 = hmix2(h2, usage);
        if (e.x == h1 && e.y == h2 && (e.x | e.y) != 0) return e.zw;
    }
    return res_lookup(a, b, usage);
}
#ifndef VALUE_PROBE_TAG
#define VALUE_PROBE_TAG 0
#endif
#ifdef VALUE_PROBE
static bool g_probe_on = false;
void probe_rec(uint site, uint2 T, uint4 v) {
    if (!g_probe_on) return;
    RWByteAddressBuffer pm = ResourceDescriptorHeap[g_miss];
    uint n; pm.InterlockedAdd(VALUE_PROBE_BASE, 1, n);
    if (n < 2000) { uint o = VALUE_PROBE_BASE + 16 + n * 32; pm.Store4(o, uint4(site, T.x, T.y, VALUE_PROBE_TAG)); pm.Store4(o + 16, v); }
}
#elif defined(VALUE_PROBE_AT)
static bool g_at_on = false;
void probe_rec(uint site, uint2 T, uint4 v) {
    if (!g_at_on) return;
    RWByteAddressBuffer pm = ResourceDescriptorHeap[g_miss];
    uint n; pm.InterlockedAdd(VALUE_PROBE_BASE, 1, n);
    if (n < 2000) { uint o = VALUE_PROBE_BASE + 16 + n * 32; pm.Store4(o, uint4(3000 + site, T.x, T.y, VALUE_PROBE_TAG)); pm.Store4(o + 16, v); }
}
#else
#define probe_rec(a, b, c)
#endif
#ifdef VALUE_PROBE_AT
void probe_at(uint site, uint2 T, uint2 xy, uint4 v) {
    if (any(xy != uint2(VALUE_PROBE_X, VALUE_PROBE_Y))) return;
    g_at_on = true;
    RWByteAddressBuffer pm = ResourceDescriptorHeap[g_miss];
    uint n; pm.InterlockedAdd(VALUE_PROBE_BASE, 1, n);
    if (n < 2000) { uint o = VALUE_PROBE_BASE + 16 + n * 32; pm.Store4(o, uint4(site, T.x, T.y, VALUE_PROBE_TAG)); pm.Store4(o + 16, v); }
}
#else
#define probe_at(a, b, c, d)
#endif
uint samp_lookup(uint4 a, uint cmp) {
    bool hit; uint2 r = table_lookup(g_samp_table, g_samp_mask, a, uint4(0, 0, 0, 0), 0x20 | (cmp << 6), hit);
    return hit ? r.x : g_null_samp + cmp;
}
float4 tex_dims(Texture1D<float4> t) { uint w, l; t.GetDimensions(0, w, l); return float4(w, 1, 1, l); }
float4 tex_dims(Texture2D<float4> t) { uint w, h, l; t.GetDimensions(0, w, h, l); return float4(w, h, 1, l); }
float4 tex_dims(Texture3D<float4> t) { uint w, h, d, l; t.GetDimensions(0, w, h, d, l); return float4(w, h, d, l); }
float4 tex_dims(Texture1DArray<float4> t) { uint w, e, l; t.GetDimensions(0, w, e, l); return float4(w, 1, e, l); }
float4 tex_dims(Texture2DArray<float4> t) { uint w, h, e, l; t.GetDimensions(0, w, h, e, l); return float4(w, h, e, l); }
static uint L;

uint64_t ptr(uint lo, uint hi) { return ((uint64_t)hi << 32) | lo; }
bool buf_in(uint4 vs, uint idx, uint off, uint bytes) {
    uint num = vs.z, stride = (vs.y >> 16) & 0x3fff, sel = (vs.w >> 28) & 3;
    if (sel == 3) return true;
    if (sel == 2 || stride == 0) return off + bytes <= num;
    return idx < num;
}
RWByteAddressBuffer win(uint64_t a, out uint off) {
    uint64_t r = a - ptr(g_gbase_lo, g_gbase_hi);
#ifdef BIGWIN
    if (r < 0x1000000000ull) { off = (uint)r & 0x1ffffffcu; return ResourceDescriptorHeap[990000u + (uint)(r >> 29)]; }
#endif
    uint c = (uint)(r >> 26);
    uint2 e = uint2(g_null_mem, 0);
    if (r < ((uint64_t)g_nchunks << 26)) { ByteAddressBuffer t = ResourceDescriptorHeap[g_chunk_table]; e = t.Load2((uint)(r >> 16) * 8); }
    off = (((uint)r & 0x3ffffffu) + e.y) & ~3u;
    return ResourceDescriptorHeap[e.x];
}
void mark_dirty(uint64_t a) {
    uint64_t r = a - ptr(g_gbase_lo, g_gbase_hi);
    if (r >= ((uint64_t)g_nchunks << 26)) return;
    uint page = (uint)(r >> 12);
    RWByteAddressBuffer d = ResourceDescriptorHeap[g_dirty];
    uint w = (page >> 5) * 4, bit = 1u << (page & 31);
    uint ln = (uint)(r >> 6);
    RWByteAddressBuffer lb = ResourceDescriptorHeap[g_lines];
    uint lw = (ln >> 5) * 4, lbit = 1u << (ln & 31);
    if (WaveActiveAllEqual(lw) && WaveActiveAllEqual(w)) {
        uint lbits = WaveActiveBitOr(lbit);
        if (WaveIsFirstLane()) {
            if ((lb.Load(lw) & lbits) != lbits) lb.InterlockedOr(lw, lbits);
            if ((d.Load(w) & bit) == 0) d.InterlockedOr(w, bit);
        }
        return;
    }
    if ((d.Load(w) & bit) == 0) d.InterlockedOr(w, bit);
    if ((lb.Load(lw) & lbit) == 0) lb.InterlockedOr(lw, lbit);
}
uint mem_ld(uint64_t a) { uint o; RWByteAddressBuffer b = win(a, o); return b.Load(o); }
void mem_st(uint64_t a, uint v) { uint o; RWByteAddressBuffer b = win(a, o); b.Store(o, v); mark_dirty(a); }
uint mem_ld8(uint64_t a) { return (mem_ld(a) >> (((uint)a & 3) * 8)) & 0xff; }
uint mem_ld16(uint64_t a) { return (mem_ld(a) >> (((uint)a & 2) * 8)) & 0xffff; }
void mem_st_bits(uint64_t a, uint v, uint bits) {
    uint sh = ((uint)a & 3) * 8, m = (bits == 32 ? 0xffffffffu : ((1u << bits) - 1)) << sh;
    if (m == 0xffffffffu) { mem_st(a, v); return; }
    uint o; RWByteAddressBuffer b = win(a, o);
    b.InterlockedAnd(o & ~3u, ~m);
    b.InterlockedOr(o & ~3u, (v << sh) & m);
    mark_dirty(a);
}
uint mem_atomic(uint64_t a, uint op, uint v, uint cmp) {
    uint o; RWByteAddressBuffer b = win(a, o); uint r = 0;
    mark_dirty(a);
    switch (op) {
    case 0: b.InterlockedAdd(o, v, r); break;
    case 1: b.InterlockedAdd(o, 0u - v, r); break;
    case 2: b.InterlockedMin(o, (int)v, r); break;
    case 3: b.InterlockedMin(o, v, r); break;
    case 4: b.InterlockedMax(o, (int)v, r); break;
    case 5: b.InterlockedMax(o, v, r); break;
    case 6: b.InterlockedAnd(o, v, r); break;
    case 7: b.InterlockedOr(o, v, r); break;
    case 8: b.InterlockedXor(o, v, r); break;
    case 9: b.InterlockedExchange(o, v, r); break;
    case 10: b.InterlockedCompareExchange(o, cmp, v, r); break;
    case 11: { r = b.Load(o); b.InterlockedCompareStore(o, r, r >= v ? 0 : r + 1); } break;
    case 12: { r = b.Load(o); b.InterlockedCompareStore(o, r, (r == 0 || r > v) ? v : r - 1); } break;
    }
    return r;
}

#ifdef FULL64
groupshared uint g_xl[128];
static uint g_xb = 0;
groupshared uint g_bal[4];
static uint g_bk = 0;
uint2 ballot(bool c) {
    uint w = WaveActiveBitOr(c ? (1u << (L & 31)) : 0u);
    GroupMemoryBarrierWithGroupSync();
    if (WaveIsFirstLane()) g_bal[L >> 5] = w;
    GroupMemoryBarrierWithGroupSync();
    return uint2(g_bal[0], g_bal[1]);
}
#define LANE_READ(x, l) xchg(x, l)
uint xchg(uint x, uint l) {
    GroupMemoryBarrierWithGroupSync();
    g_xl[L] = x;
    GroupMemoryBarrierWithGroupSync();
    return g_xl[l & 63];
}
#else
uint2 ballot(bool c) {
    uint b = WaveActiveBitOr(c ? 1u << (L & 31) : 0u);
    if (W == 32) return uint2(b, 0);
    return (L & 32) ? uint2(0, b) : uint2(b, 0);
}
#endif
bool lane_on_at(uint2 m, uint l) { return l < 32 ? ((m.x >> l) & 1) != 0 : ((m.y >> (l - 32)) & 1) != 0; }
bool lane_on(uint2 m) { return lane_on_at(m, L); }
#ifdef LANE_TABLE
static uint g_hw[32];
void lane_table_init() { [unroll] for (uint k = 0; k < 32; ++k) g_hw[k] = firstbitlow(WaveActiveBallot((L & 31) == k).x); }
uint hw_lane(uint l) { return g_hw[l & 31]; }
#else
uint hw_lane(uint l) { return WaveGetLaneIndex() - (L & 31) + (l & 31); }
#endif
#ifdef FULL64
#define LDS_SYNC() GroupMemoryBarrierWithGroupSync()
uint read_lane(uint x, uint l) { return xchg(x, l); }
uint first_active(uint x, bool act) {
    uint2 b = ballot(act);
    return xchg(x, b.x ? firstbitlow(b.x) : b.y ? 32 + firstbitlow(b.y) : 0);
}
#else
#define LDS_SYNC()
uint read_lane(uint x, uint l) { return WaveReadLaneAt(x, hw_lane(l)); }
uint first_active(uint x, bool act) {
    uint b = WaveActiveBitOr(act ? 1u << (L & 31) : 0u);
    return WaveReadLaneAt(x, hw_lane(b ? firstbitlow(b) : 0));
}
#endif
uint mbcnt(uint m, uint base, uint lo) { uint n = lo ? min(L, 32) : (L > 32 ? L - 32 : 0); return countbits(n >= 32 ? m : (m & ((1u << n) - 1))) + base; }

uint dpp16(uint x, uint ctrl, bool bc, bool fi, uint rowm, uint bankm, uint2 exec_, out bool wr) {
    uint r = L & 15, row = L >> 4; int src = -1;
    if (ctrl < 0x100) src = (int)((L & ~3u) | ((ctrl >> ((L & 3) * 2)) & 3));
    else if (ctrl >= 0x101 && ctrl <= 0x10f) { int t = (int)r + (int)(ctrl - 0x100); src = t < 16 ? (int)(row * 16) + t : -1; }
    else if (ctrl >= 0x111 && ctrl <= 0x11f) { int t = (int)r - (int)(ctrl - 0x110); src = t >= 0 ? (int)(row * 16) + t : -1; }
    else if (ctrl >= 0x121 && ctrl <= 0x12f) src = (int)(row * 16 + ((r - (ctrl - 0x120)) & 15));
    else if (ctrl == 0x140) src = (int)(row * 16 + 15 - r);
    else if (ctrl == 0x141) src = (int)(row * 16 + (r & 8) + 7 - (r & 7));
    else if (ctrl >= 0x150 && ctrl <= 0x15f) src = (int)(row * 16 + (ctrl - 0x150));
    else if (ctrl >= 0x160 && ctrl <= 0x16f) src = (int)(row * 16 + (r ^ (ctrl - 0x160)));
    bool valid = src >= 0 && (fi || lane_on_at(exec_, (uint)src));
    #ifdef FULL64
    uint v = LANE_READ(x, src >= 0 ? (uint)src : L);
#else
    uint v = WaveReadLaneAt(x, hw_lane(src >= 0 ? (uint)src : L));
#endif
    wr = ((rowm >> (row & 3)) & 1) && ((bankm >> (r >> 2)) & 1) && (valid || bc);
    return valid ? v : 0u;
}
uint dpp8(uint x, uint sel, bool fi, uint2 exec_, out bool wr) {
    uint src = (L & ~7u) | ((sel >> ((L & 7) * 3)) & 7);
    bool valid = fi || lane_on_at(exec_, src);
    wr = true;
#ifdef FULL64
    uint v = LANE_READ(x, src);
#else
    uint v = WaveReadLaneAt(x, hw_lane(src));
#endif
    return valid ? v : 0u;
}
uint sdwa_sel(uint x, uint sel, bool sext) {
    if (sel >= 6) return x;
    uint bits = sel < 4 ? 8 : 16, sh = sel < 4 ? sel * 8 : (sel - 4) * 16;
    uint v = (x >> sh) & ((1u << bits) - 1);
    if (sext && (v >> (bits - 1))) v |= ~((1u << bits) - 1);
    return v;
}
uint sdwa_dst(uint old, uint v, uint sel, uint unused) {
    if (sel >= 6) return v;
    uint bits = sel < 4 ? 8 : 16, sh = sel < 4 ? sel * 8 : (sel - 4) * 16, m = ((1u << bits) - 1) << sh;
    uint r = (v << sh) & m;
    if (unused == 2) return (old & ~m) | r;
    if (unused == 1 && ((v >> (bits - 1)) & 1)) r |= ~((1u << (sh + bits)) - 1);
    return r;
}
bool fclass(float x, uint m) {
    uint u = asuint(x); bool neg = (u >> 31) != 0; uint e = (u >> 23) & 0xff, f = u & 0x7fffff;
    uint bit;
    if (e == 0xff) bit = f ? ((f & 0x400000) ? 1 : 0) : (neg ? 2 : 9);
    else if (e == 0) bit = f ? (neg ? 4 : 7) : (neg ? 5 : 6);
    else bit = neg ? 3 : 8;
    return ((m >> bit) & 1) != 0;
}
float cube_id(float x, float y, float z) {
    if (abs(z) >= abs(x) && abs(z) >= abs(y)) return z < 0 ? 5.0f : 4.0f;
    if (abs(y) >= abs(x)) return y < 0 ? 3.0f : 2.0f;
    return x < 0 ? 1.0f : 0.0f;
}
float cube_sc(float x, float y, float z) {
    if (abs(z) >= abs(x) && abs(z) >= abs(y)) return z < 0 ? -x : x;
    if (abs(y) >= abs(x)) return x;
    return x < 0 ? z : -z;
}
float cube_tc(float x, float y, float z) {
    if (abs(z) >= abs(x) && abs(z) >= abs(y)) return -y;
    if (abs(y) >= abs(x)) return y < 0 ? -z : z;
    return -y;
}
float cube_ma(float x, float y, float z) {
    if (abs(z) >= abs(x) && abs(z) >= abs(y)) return 2.0f * z;
    if (abs(y) >= abs(x)) return 2.0f * y;
    return 2.0f * x;
}

void fmt_info(uint f, out uint4 bits, out uint cls) {
    bits = 0; cls = 4;
    if (f >= 1 && f <= 6) { bits = uint4(8, 0, 0, 0); cls = f - 1; }
    else if (f >= 7 && f <= 13) { bits = uint4(16, 0, 0, 0); cls = f - 7; }
    else if (f >= 14 && f <= 19) { bits = uint4(8, 8, 0, 0); cls = f - 14; }
    else if (f >= 20 && f <= 22) { bits = uint4(32, 0, 0, 0); cls = f - 20 + 4; }
    else if (f >= 23 && f <= 29) { bits = uint4(16, 16, 0, 0); cls = f - 23; }
    else if (f >= 30 && f <= 36) { bits = uint4(11, 11, 10, 0); cls = f - 30; }
    else if (f >= 37 && f <= 43) { bits = uint4(10, 11, 11, 0); cls = f - 37; }
    else if (f >= 44 && f <= 49) { bits = uint4(2, 10, 10, 10); cls = f - 44; }
    else if (f >= 50 && f <= 55) { bits = uint4(10, 10, 10, 2); cls = f - 50; }
    else if (f >= 56 && f <= 61) { bits = uint4(8, 8, 8, 8); cls = f - 56; }
    else if (f >= 62 && f <= 64) { bits = uint4(32, 32, 0, 0); cls = f - 62 + 4; }
    else if (f >= 65 && f <= 71) { bits = uint4(16, 16, 16, 16); cls = f - 65; }
    else if (f >= 72 && f <= 74) { bits = uint4(32, 32, 32, 0); cls = f - 72 + 4; }
    else if (f >= 75 && f <= 77) { bits = uint4(32, 32, 32, 32); cls = f - 75 + 4; }
}
uint fmt_comp(uint64_t a, uint4 bits, uint cls, uint c) {
    if (bits[c] == 0) return c == 3 ? (cls >= 4 && cls <= 5 ? 1u : asuint(1.0f)) : 0u;
    uint off = 0; [unroll] for (uint k = 0; k < 4; ++k) if (k < c) off += bits[k];
    uint n = bits[c];
    uint raw;
    if (n == 32) raw = mem_ld(a + off / 8);
    else { uint64_t b = a + off / 8; uint sh = off & 7; uint64_t w = ptr(mem_ld(b), mem_ld(b + 4)); raw = (uint)((w >> (((uint)b & 3) * 8 + sh)) & ((1u << n) - 1)); }
    if (n == 32) return raw;
    int sx = (int)(raw << (32 - n)) >> (32 - n);
    switch (cls) {
    case 0: return asuint((float)raw / (float)((1u << n) - 1));
    case 1: return asuint(max((float)sx / (float)((1u << (n - 1)) - 1), -1.0f));
    case 2: return asuint((float)raw);
    case 3: return asuint((float)sx);
    case 4: return raw;
    case 5: return (uint)sx;
    default:
        if (n == 16) return asuint(f16tof32(raw));
        {
            uint mb = n - 5, e = raw >> mb, m = raw & ((1u << mb) - 1);
            if (e == 31) return m ? 0x7fc00000u : 0x7f800000u;
            float fm = (float)m / (float)(1u << mb);
            return asuint(e == 0 ? fm * exp2(-14.0f) : (1.0f + fm) * exp2((float)e - 15.0f));
        }
    }
}
uint fmt_load(uint4 vs, uint64_t a, uint k) {
    uint sel = (vs.w >> (3 * k)) & 7;
    uint4 bits; uint cls; fmt_info((vs.w >> 12) & 0x7f, bits, cls);
    if (sel == 0) return 0u;
    if (sel == 1) return cls >= 4 && cls <= 5 ? 1u : asuint(1.0f);
    return fmt_comp(a, bits, cls, sel - 4);
}
void fmt_store(uint4 vs, uint64_t a, uint k, uint v) {
    uint4 bits; uint cls; fmt_info((vs.w >> 12) & 0x7f, bits, cls);
    uint n = bits[k]; if (n == 0) return;
    uint off = 0; [unroll] for (uint j = 0; j < 4; ++j) if (j < k) off += bits[j];
    uint raw = v;
    if (cls == 0) raw = (uint)round(saturate(asfloat(v)) * (float)((1u << n) - 1));
    else if (cls == 1) raw = (uint)(int)round(clamp(asfloat(v), -1.0f, 1.0f) * (float)((1u << (n - 1)) - 1));
    else if (cls == 6 && n == 16) raw = f2h(asfloat(v), false);
    if (n == 32) mem_st(a + off / 8, raw);
    else mem_st_bits(a + off / 8, raw, n);
}
"""

FLOAT_INLINE = {240: "0.5f", 241: "-0.5f", 242: "1.0f", 243: "-1.0f", 244: "2.0f", 245: "-2.0f", 246: "4.0f",
                247: "-4.0f", 248: "0.15915494f"}
CMP_SYM = {"lt": "<", "eq": "==", "le": "<=", "gt": ">", "lg": "!=", "ne": "!=", "ge": ">=",
           "neq": None, "nlt": None, "nle": None, "ngt": None, "nge": None, "nlg": None}
NOT_CMP = {"neq": "==", "nlt": "<", "nle": "<=", "ngt": ">", "nge": ">=", "nlg": "!="}



INDEX_PULL = r"""#ifdef INDEX_PULL
#ifdef INDEX_PULL8
static uint g_ip_slot = 0;
#define IP_HEAP 101
#define IP_BASE (g_ip_slot * 32)
#else
#define IP_HEAP 7
#define IP_BASE 0
#endif
#if defined(INDEX_PULL8) && !defined(PS_IN_A)
#define IP_ARG_BODY , uint ip_slot : SV_StartInstanceLocation
#define IP_SET_BODY g_ip_slot = ip_slot;
#else
#define IP_ARG_BODY
#define IP_SET_BODY
#endif
#if defined(INDEX_PULL8) && defined(PS_IN_A)
#define IP_ARG_WRAP , uint ip_slot : SV_StartInstanceLocation
#define IP_SET_WRAP g_ip_slot = ip_slot;
#else
#define IP_ARG_WRAP
#define IP_SET_WRAP
#endif
uint ip_index(uint vid) {
    RWByteAddressBuffer P = ResourceDescriptorHeap[IP_HEAP];
    uint4 p = P.Load4(IP_BASE);
    if (p.z == 0) return vid;
    uint bv = P.Load(IP_BASE + 16);
    uint64_t a = ptr(p.x, p.y) + (uint64_t)(p.w + vid) * p.z;
    uint i = p.z == 4 ? mem_ld(a) : mem_ld16(a);
    return i + bv;
}
uint ip_first_instance() { RWByteAddressBuffer P = ResourceDescriptorHeap[IP_HEAP]; return P.Load(IP_BASE + 20); }
#else
#define IP_ARG_BODY
#define IP_SET_BODY
#define IP_ARG_WRAP
#define IP_SET_WRAP
#endif
"""


RT_TYPES = """
#ifndef RT_UINT_MASK
#define RT_UINT_MASK 0
#endif
#ifndef RT_SINT_MASK
#define RT_SINT_MASK 0
#endif
#if (RT_UINT_MASK >> 0) & 1
#define OT0 uint4
#define OSEL0(f, i) (i)
#elif (RT_SINT_MASK >> 0) & 1
#define OT0 int4
#define OSEL0(f, i) asint(i)
#else
#define OT0 float4
#define OSEL0(f, i) (f)
#endif
#if (RT_UINT_MASK >> 1) & 1
#define OT1 uint4
#define OSEL1(f, i) (i)
#elif (RT_SINT_MASK >> 1) & 1
#define OT1 int4
#define OSEL1(f, i) asint(i)
#else
#define OT1 float4
#define OSEL1(f, i) (f)
#endif
#if (RT_UINT_MASK >> 2) & 1
#define OT2 uint4
#define OSEL2(f, i) (i)
#elif (RT_SINT_MASK >> 2) & 1
#define OT2 int4
#define OSEL2(f, i) asint(i)
#else
#define OT2 float4
#define OSEL2(f, i) (f)
#endif
#if (RT_UINT_MASK >> 3) & 1
#define OT3 uint4
#define OSEL3(f, i) (i)
#elif (RT_SINT_MASK >> 3) & 1
#define OT3 int4
#define OSEL3(f, i) asint(i)
#else
#define OT3 float4
#define OSEL3(f, i) (f)
#endif
#if (RT_UINT_MASK >> 4) & 1
#define OT4 uint4
#define OSEL4(f, i) (i)
#elif (RT_SINT_MASK >> 4) & 1
#define OT4 int4
#define OSEL4(f, i) asint(i)
#else
#define OT4 float4
#define OSEL4(f, i) (f)
#endif
#if (RT_UINT_MASK >> 5) & 1
#define OT5 uint4
#define OSEL5(f, i) (i)
#elif (RT_SINT_MASK >> 5) & 1
#define OT5 int4
#define OSEL5(f, i) asint(i)
#else
#define OT5 float4
#define OSEL5(f, i) (f)
#endif
#if (RT_UINT_MASK >> 6) & 1
#define OT6 uint4
#define OSEL6(f, i) (i)
#elif (RT_SINT_MASK >> 6) & 1
#define OT6 int4
#define OSEL6(f, i) asint(i)
#else
#define OT6 float4
#define OSEL6(f, i) (f)
#endif
#if (RT_UINT_MASK >> 7) & 1
#define OT7 uint4
#define OSEL7(f, i) (i)
#elif (RT_SINT_MASK >> 7) & 1
#define OT7 int4
#define OSEL7(f, i) asint(i)
#else
#define OT7 float4
#define OSEL7(f, i) (f)
#endif"""

FMT_STORE_N = r"""
void fmt_store_n(uint4 vs, uint64_t a, uint4 v, uint nc) {
    uint4 bits; uint cls; fmt_info((vs.w >> 12) & 0x7f, bits, cls);
    uint have = 0, total = 0;
    [unroll] for (uint k = 0; k < 4; ++k) { if (bits[k] != 0) { have = k + 1; total += bits[k]; } }
    bool packed = have != 0 && nc >= have && (total == 32 || total == 64) && bits.x < 32 && ((uint)a & 3) == 0;
    if (!packed) { [unroll] for (uint k2 = 0; k2 < 4; ++k2) if (k2 < nc) fmt_store(vs, a, k2, v[k2]); return; }
    uint lo = 0, hi = 0, off = 0;
    [unroll] for (uint k3 = 0; k3 < 4; ++k3) {
        uint n = bits[k3];
        if (n == 0) continue;
        uint raw = v[k3];
        if (cls == 0) raw = (uint)round(saturate(asfloat(raw)) * (float)((1u << n) - 1));
        else if (cls == 1) raw = (uint)(int)round(clamp(asfloat(raw), -1.0f, 1.0f) * (float)((1u << (n - 1)) - 1));
        else if (cls == 6 && n == 16) raw = f2h(asfloat(raw), false);
        raw &= (1u << n) - 1;
        if (off < 32) lo |= raw << off; else hi |= raw << (off - 32);
        off += n;
    }
    mem_st(a, lo);
    if (total == 64) mem_st(a + 4, hi);
}
"""

def _cg_switch(name):
    return os.environ.get(name, "") not in ("", "0")


def _cg_switch_on(name):
    return os.environ.get(name, "1") != "0"


WINCACHE_HLSL = r"""
uint2 win_key(uint64_t b) {
    uint64_t r = b - ptr(g_gbase_lo, g_gbase_hi);
    uint2 e = uint2(g_null_mem, 0);
    if (r < ((uint64_t)g_nchunks << 26)) { ByteAddressBuffer t = ResourceDescriptorHeap[g_chunk_table]; e = t.Load2((uint)(r >> 26) * 8); }
    return e;
}
bool wc_ok(uint lo, int64_t k, uint2 e, out uint off) {
    int64_t t = (int64_t)((lo - g_gbase_lo) & 0x3ffffffu) + k;
    off = ((uint)t + e.y) & ~3u;
    return t >= 0 && t < 0x4000000;
}
uint wc_win(uint lo, int64_t k, uint2 e, uint64_t a, out uint off) {
    if (wc_ok(lo, k, e, off)) return e.x;
    uint64_t r = a - ptr(g_gbase_lo, g_gbase_hi);
    uint2 f = uint2(g_null_mem, 0);
    if (r < ((uint64_t)g_nchunks << 26)) { ByteAddressBuffer t = ResourceDescriptorHeap[g_chunk_table]; f = t.Load2((uint)(r >> 26) * 8); }
    off = (((uint)r & 0x3ffffffu) + f.y) & ~3u;
    return f.x;
}
uint wc_win32(uint lo, int k, uint2 e, uint64_t a, out uint off) {
    int t = (int)((lo - g_gbase_lo) & 0x3ffffffu) + k;
    if (t >= 0 && t < 0x4000000) { off = ((uint)t + e.y) & ~3u; return e.x; }
    return wc_win(lo, (int64_t)k, e, a, off);
}
uint2 wc_key(uint lo, int64_t k, uint2 e, uint64_t a) {
    uint o;
    if (wc_ok(lo, k, e, o)) return e;
    return win_key(a);
}
"""

TYPEDLOAD_HLSL = r"""
uint fmt_pick(uint4 b, uint c) { return c == 0 ? b.x : c == 1 ? b.y : c == 2 ? b.z : b.w; }
uint fmt_conv(uint raw, uint n, uint cls) {
    int sx = (int)(raw << (32 - n)) >> (32 - n);
    switch (cls) {
    case 0: return asuint((float)raw / (float)((1u << n) - 1));
    case 1: return asuint(max((float)sx / (float)((1u << (n - 1)) - 1), -1.0f));
    case 2: return asuint((float)raw);
    case 3: return asuint((float)sx);
    case 4: return raw;
    case 5: return (uint)sx;
    default:
        if (n == 16) return asuint(f16tof32(raw));
        {
            uint mb = n - 5, e = raw >> mb, m = raw & ((1u << mb) - 1);
            if (e == 31) return m ? 0x7fc00000u : 0x7f800000u;
            float fm = (float)m / (float)(1u << mb);
            return asuint(e == 0 ? fm * exp2(-14.0f) : (1.0f + fm) * exp2((float)e - 15.0f));
        }
    }
}
uint4 fmt_load_n(uint4 vs, uint64_t a, uint2 e, uint nc) {
    uint4 bits; uint cls; fmt_info((vs.w >> 12) & 0x7f, bits, cls);
    uint one = cls >= 4 && cls <= 5 ? 1u : asuint(1.0f);
    uint ua = (uint)(a - ptr(g_gbase_lo, g_gbase_hi)) & 0x3ffffffu, oraw = ua + e.y, al = (uint)a & 3u;
    bool sel_ok = true;
    [unroll] for (uint q0 = 0; q0 < 4; ++q0) { uint s0 = (vs.w >> (3 * q0)) & 7; if (q0 < nc && (s0 == 2 || s0 == 3)) sel_ok = false; }
    uint4 r = uint4(0u, 0u, 0u, 0u);
    [branch] if (sel_ok && ua + 32u <= 0x4000000u && (oraw & 3u) == al) {
        RWByteAddressBuffer mb = ResourceDescriptorHeap[e.x];
        uint o = oraw & ~3u, tot = bits.x + bits.y + bits.z + bits.w;
        uint nd = tot ? ((al * 8 + tot - 1) >> 5) + 1 : 0;
        uint D0 = 0, D1 = 0, D2 = 0, D3 = 0;
        if (nd > 0) D0 = mb.Load(o);
        if (nd > 1) D1 = mb.Load(o + 4);
        if (nd > 2) D2 = mb.Load(o + 8);
        if (nd > 3) D3 = mb.Load(o + 12);
        [unroll] for (uint q = 0; q < 4; ++q) {
            if (q >= nc) break;
            uint sel = (vs.w >> (3 * q)) & 7, x = 0u;
            if (sel == 1) x = one;
            else if (sel >= 4) {
                uint c = sel - 4, n = fmt_pick(bits, c);
                if (n == 0) x = c == 3 ? one : 0u;
                else {
                    uint bp = al * 8 + (c > 0 ? bits.x : 0u) + (c > 1 ? bits.y : 0u) + (c > 2 ? bits.z : 0u), j = bp >> 5;
                    uint l32 = j == 0 ? D0 : j == 1 ? D1 : j == 2 ? D2 : D3;
                    uint h32 = j == 0 ? D1 : j == 1 ? D2 : j == 2 ? D3 : 0u;
                    x = n == 32 ? l32 : fmt_conv((uint)((ptr(l32, h32) >> (bp & 31)) & ((1u << n) - 1)), n, cls);
                }
            }
            r[q] = x;
        }
    } else {
        [loop] for (uint q2 = 0; q2 < nc; ++q2) r[q2] = fmt_load(vs, a, q2);
    }
    return r;
}
"""

SHRINK_HLSL = r"""
static const uint FMT_TAB[512] = {
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x0008u, 0x0200u, 0x0200u, 0x0200u, 0x2008u, 0x2200u, 0x2200u, 0x2200u, 0x4008u, 0x4200u, 0x4200u, 0x4200u,
    0x6008u, 0x6200u, 0x6200u, 0x6200u, 0x8008u, 0x8200u, 0x8200u, 0x8200u, 0xa008u, 0xa200u, 0xa200u, 0xa200u, 0x0010u, 0x0400u, 0x0400u, 0x0400u,
    0x2010u, 0x2400u, 0x2400u, 0x2400u, 0x4010u, 0x4400u, 0x4400u, 0x4400u, 0x6010u, 0x6400u, 0x6400u, 0x6400u, 0x8010u, 0x8400u, 0x8400u, 0x8400u,
    0xa010u, 0xa400u, 0xa400u, 0xa400u, 0xc010u, 0xc400u, 0xc400u, 0xc400u, 0x0008u, 0x0208u, 0x0400u, 0x0400u, 0x2008u, 0x2208u, 0x2400u, 0x2400u,
    0x4008u, 0x4208u, 0x4400u, 0x4400u, 0x6008u, 0x6208u, 0x6400u, 0x6400u, 0x8008u, 0x8208u, 0x8400u, 0x8400u, 0xa008u, 0xa208u, 0xa400u, 0xa400u,
    0x8020u, 0x8800u, 0x8800u, 0x8800u, 0xa020u, 0xa800u, 0xa800u, 0xa800u, 0xc020u, 0xc800u, 0xc800u, 0xc800u, 0x0010u, 0x0410u, 0x0800u, 0x0800u,
    0x2010u, 0x2410u, 0x2800u, 0x2800u, 0x4010u, 0x4410u, 0x4800u, 0x4800u, 0x6010u, 0x6410u, 0x6800u, 0x6800u, 0x8010u, 0x8410u, 0x8800u, 0x8800u,
    0xa010u, 0xa410u, 0xa800u, 0xa800u, 0xc010u, 0xc410u, 0xc800u, 0xc800u, 0x000bu, 0x02cbu, 0x058au, 0x0800u, 0x200bu, 0x22cbu, 0x258au, 0x2800u,
    0x400bu, 0x42cbu, 0x458au, 0x4800u, 0x600bu, 0x62cbu, 0x658au, 0x6800u, 0x800bu, 0x82cbu, 0x858au, 0x8800u, 0xa00bu, 0xa2cbu, 0xa58au, 0xa800u,
    0xc00bu, 0xc2cbu, 0xc58au, 0xc800u, 0x000au, 0x028bu, 0x054bu, 0x0800u, 0x200au, 0x228bu, 0x254bu, 0x2800u, 0x400au, 0x428bu, 0x454bu, 0x4800u,
    0x600au, 0x628bu, 0x654bu, 0x6800u, 0x800au, 0x828bu, 0x854bu, 0x8800u, 0xa00au, 0xa28bu, 0xa54bu, 0xa800u, 0xc00au, 0xc28bu, 0xc54bu, 0xc800u,
    0x0002u, 0x008au, 0x030au, 0x058au, 0x2002u, 0x208au, 0x230au, 0x258au, 0x4002u, 0x408au, 0x430au, 0x458au, 0x6002u, 0x608au, 0x630au, 0x658au,
    0x8002u, 0x808au, 0x830au, 0x858au, 0xa002u, 0xa08au, 0xa30au, 0xa58au, 0x000au, 0x028au, 0x050au, 0x0782u, 0x200au, 0x228au, 0x250au, 0x2782u,
    0x400au, 0x428au, 0x450au, 0x4782u, 0x600au, 0x628au, 0x650au, 0x6782u, 0x800au, 0x828au, 0x850au, 0x8782u, 0xa00au, 0xa28au, 0xa50au, 0xa782u,
    0x0008u, 0x0208u, 0x0408u, 0x0608u, 0x2008u, 0x2208u, 0x2408u, 0x2608u, 0x4008u, 0x4208u, 0x4408u, 0x4608u, 0x6008u, 0x6208u, 0x6408u, 0x6608u,
    0x8008u, 0x8208u, 0x8408u, 0x8608u, 0xa008u, 0xa208u, 0xa408u, 0xa608u, 0x8020u, 0x8820u, 0x9000u, 0x9000u, 0xa020u, 0xa820u, 0xb000u, 0xb000u,
    0xc020u, 0xc820u, 0xd000u, 0xd000u, 0x0010u, 0x0410u, 0x0810u, 0x0c10u, 0x2010u, 0x2410u, 0x2810u, 0x2c10u, 0x4010u, 0x4410u, 0x4810u, 0x4c10u,
    0x6010u, 0x6410u, 0x6810u, 0x6c10u, 0x8010u, 0x8410u, 0x8810u, 0x8c10u, 0xa010u, 0xa410u, 0xa810u, 0xac10u, 0xc010u, 0xc410u, 0xc810u, 0xcc10u,
    0x8020u, 0x8820u, 0x9020u, 0x9800u, 0xa020u, 0xa820u, 0xb020u, 0xb800u, 0xc020u, 0xc820u, 0xd020u, 0xd800u, 0x8020u, 0x8820u, 0x9020u, 0x9820u,
    0xa020u, 0xa820u, 0xb020u, 0xb820u, 0xc020u, 0xc820u, 0xd020u, 0xd820u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u,
    0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u, 0x8000u
};
uint fmt_load_s(uint4 vs, uint64_t a, uint k) {
    uint sel = (vs.w >> (3 * k)) & 7, f = (vs.w >> 12) & 0x7f;
    uint cls = (FMT_TAB[f * 4] >> 13) & 7;
    uint one = cls >= 4 && cls <= 5 ? 1u : asuint(1.0f);
    if (sel == 0) return 0u;
    if (sel == 1) return one;
    if (sel < 4) return 0u;
    uint c = sel - 4, e = FMT_TAB[f * 4 + c], n = e & 63, off = (e >> 6) & 127;
    if (n == 0) return c == 3 ? one : 0u;
    uint64_t b = a + off / 8; uint lo = mem_ld(b), hi = mem_ld(b + 4);
    if (n == 32) return lo;
    uint raw = (uint)((ptr(lo, hi) >> (((uint)b & 3) * 8 + (off & 7))) & ((1u << n) - 1));
    int sx = (int)(raw << (32 - n)) >> (32 - n);
    if (cls >= 6) {
        if (n == 16) return asuint(f16tof32(raw));
        {
            uint mb = n - 5, e = raw >> mb, m = raw & ((1u << mb) - 1);
            if (e == 31) return m ? 0x7fc00000u : 0x7f800000u;
            float fm = (float)m / (float)(1u << mb);
            return asuint(e == 0 ? fm * exp2(-14.0f) : (1.0f + fm) * exp2((float)e - 15.0f));
        }
    }
    bool sg = (cls & 1u) != 0;
    if (cls >= 4) return sg ? (uint)sx : raw;
    float xf = sg ? (float)sx : (float)raw;
    if (cls >= 2) return asuint(xf);
    float q = xf / (float)(sg ? (1u << (n - 1)) - 1 : (1u << n) - 1);
    return asuint(sg ? max(q, -1.0f) : q);
}
uint4 fmt_load_v(uint4 vs, uint64_t a, uint nc) {
    uint4 r = uint4(0u, 0u, 0u, 0u);
    [loop] for (uint k = 0; k < nc; ++k) r = uint4(r.yzw, fmt_load_s(vs, a, k));
    return r;
}
"""

TEXONCE_HLSL = r"""
struct LkRes { uint2 r; bool hit; };
LkRes table_find(uint tbl, uint mask, uint4 a, uint4 b, uint usage) {
    LkRes o; o.r = uint2(0, 0); o.hit = false;
    uint h1 = 2166136261u, h2 = 0x9e3779b9u;
    [unroll] for (uint k = 0; k < 4; ++k) { h1 = hmix(h1, a[k]); h2 = hmix2(h2, a[k]); }
    { uint4 hb = hkey_b(b, usage); [unroll] for (uint k2 = 0; k2 < 4; ++k2) { h1 = hmix(h1, hb[k2]); h2 = hmix2(h2, hb[k2]); } }
    h1 = hmix(h1, usage); h2 = hmix2(h2, usage);
    if (tbl != 0) {
        ByteAddressBuffer t = ResourceDescriptorHeap[tbl];
        uint ts = table_slot(h1, h2);
        for (uint p = 0; p < 8; ++p) {
            uint4 e = t.Load4(((ts + p) & mask) * 16);
            if (e.x == h1 && e.y == h2) { o.r = e.zw; o.hit = true; return o; }
            if (e.x == 0 && e.y == 0) break;
        }
    }
    return o;
}
void table_miss(uint4 a, uint4 b, uint usage) {
    uint h1 = 2166136261u, h2 = 0x9e3779b9u;
    [unroll] for (uint k = 0; k < 4; ++k) { h1 = hmix(h1, a[k]); h2 = hmix2(h2, a[k]); }
    { uint4 hb = hkey_b(b, usage); [unroll] for (uint k2 = 0; k2 < 4; ++k2) { h1 = hmix(h1, hb[k2]); h2 = hmix2(h2, hb[k2]); } }
    h1 = hmix(h1, usage); h2 = hmix2(h2, usage);
    RWByteAddressBuffer m = ResourceDescriptorHeap[g_miss];
    if (WaveIsFirstLane() && m.Load(0) < g_miss_cap) {
        uint n; m.InterlockedAdd(0, 1, n);
        if (n < g_miss_cap) {
            uint o = 16 + n * 48;
            m.Store4(o, a); m.Store4(o + 16, b); m.Store4(o + 32, uint4(usage, h1, h2, 0));
        }
    }
}
LkRes res_find(uint4 a, uint4 b, uint usage) { return table_find(g_res_table, g_res_mask, a, b, usage); }
LkRes samp_find(uint4 a, uint cmp) { return table_find(g_samp_table, g_samp_mask, a, uint4(0, 0, 0, 0), 0x20 | (cmp << 6)); }
uint2 res_use(LkRes k, uint4 a, uint4 b, uint usage) {
    if (k.hit) return k.r;
    table_miss(a, b, usage);
    return uint2(((usage & 0x10) ? g_null_uav : g_null_srv) + (usage & 7) * 3, 0);
}
uint samp_use(LkRes k, uint4 a, uint cmp) {
    if (k.hit) return k.r.x;
    table_miss(a, uint4(0, 0, 0, 0), 0x20 | (cmp << 6));
    return g_null_samp + cmp;
}
"""

ND_HLSL = r"""
ByteAddressBuffer g_nd : register(t0, space0);
uint nd_state(uint b) { return g_nd.Load(b * 48 + 32); }
uint nd_eb(uint b) { return g_nd.Load(b * 48 + 36); }
bool nd_ok4(uint b, uint4 a) { return nd_state(b) != 0xffffffffu && all(g_nd.Load4(b * 48) == a); }
bool nd_ok8(uint b, uint4 a, uint4 c) {
    return nd_state(b) != 0xffffffffu && all(g_nd.Load4(b * 48) == a) && all(hkey_b(g_nd.Load4(b * 48 + 16), 0u) == hkey_b(c, 0u));
}
uint4 nd_swz(uint4 x, uint dw3, uint st) {
    uint one = st == 0u ? asuint(1.0f) : 1u;
    uint4 r = uint4(0u, 0u, 0u, 0u);
    [unroll] for (uint k = 0; k < 4; ++k) {
        uint sel = (dw3 >> (3 * k)) & 7u;
        r[k] = sel == 1u ? one : sel == 4u ? x.x : sel == 5u ? x.y : sel == 6u ? x.z : sel == 7u ? x.w : 0u;
    }
    return r;
}
"""


def _nd_buf_prov(insts, nuser, base=0):
    tp = tex_prov
    prov = {base + i: ("U", i) for i in range(nuser)}
    out = {}

    def forget(*regs):
        for r in regs:
            prov.pop(r, None)

    for ins in insts:
        e, n, w = ins.enc, ins.name, ins.w
        if e == "SOP1":
            dst, src = (w[0] >> 16) & 0x7F, w[0] & 0xFF
            wide = n.endswith("_b64") or n.endswith("_u64") or n.endswith("_i64") or "saveexec" in n
            if n == "s_mov_b32":
                p = prov.get(src) if src < 128 else None
                forget(dst)
                if p: prov[dst] = p
            elif n == "s_mov_b64":
                p0 = prov.get(src) if src < 127 else None
                p1 = prov.get(src + 1) if src < 127 else None
                forget(dst, dst + 1)
                if p0: prov[dst] = p0
                if p1: prov[dst + 1] = p1
            else:
                forget(dst, dst + 1) if wide else forget(dst)
            if "saveexec" in n:
                forget(126, 127)
        elif e == "SOP2":
            dst = (w[0] >> 16) & 0x7F
            wide = "_b64" in n or "_u64" in n or "_i64" in n
            forget(dst, dst + 1) if wide else forget(dst)
        elif e == "SOPK":
            if not n.startswith("s_cmpk"):
                forget((w[0] >> 16) & 0x7F)
        elif e == "SMEM":
            if n not in tp.SMEM_COUNTS:
                if n in ("s_memtime", "s_memrealtime"):
                    d = (w[0] >> 6) & 0x7F
                    forget(d, d + 1)
                continue
            sbase = (w[0] & 0x3F) * 2
            sdata = (w[0] >> 6) & 0x7F
            off = tp._sx(w[1] & 0x1FFFFF, 21)
            soff = (w[1] >> 25) & 0x7F
            bsrc = tp._contig(prov, sbase, 2)
            cnt = tp.SMEM_COUNTS[n]
            forget(*range(sdata, sdata + cnt))
            if bsrc is not None and soff == 0x7D:
                vb = 1 if n.startswith("s_buffer") else 0
                node = "L(%s,%d,%d)" % (bsrc, off, vb)
                tp._NODES[node] = (bsrc, off, vb)
                for k in range(cnt):
                    prov[sdata + k] = (node, k)
        elif e == "VOP1":
            if n == "v_readfirstlane_b32":
                forget((w[0] >> 17) & 0xFF)
        elif e == "VOPC":
            forget(126, 127) if n.startswith("v_cmpx") else forget(106, 107)
        elif e == "VOP2":
            if "_co_" in n or n.startswith(("v_addc", "v_subb", "v_cndmask")):
                forget(106, 107)
        elif e == "VOP3":
            vdst = w[0] & 0xFF
            if n.startswith("v_cmpx"):
                forget(126, 127)
            elif n.startswith(("v_readlane", "v_cmp", "v_readfirstlane")):
                forget(vdst, vdst + 1)
            if n.startswith(tp.VOP3B):
                sd = (w[0] >> 8) & 0x7F
                forget(sd, sd + 1)
        elif e == "MUBUF":
            if n.startswith("buffer_") and not n.endswith("_inv"):
                src = tp._contig(prov, ((w[1] >> 16) & 0x1F) * 4, 4)
                if src is not None:
                    out[ins.i] = src
    return out


class _NdAbort(Exception):
    pass


DPP16_FULL64 = """    #ifdef FULL64
    uint v = LANE_READ(x, src >= 0 ? (uint)src : L);"""
DPP8_FULL64 = """#ifdef FULL64
    uint v = LANE_READ(x, src);"""


def cg_prelude(prelude, dpphalf):
    if not dpphalf:
        return prelude
    assert prelude.count(DPP16_FULL64) == 1 and prelude.count(DPP8_FULL64) == 1
    return (prelude.replace(DPP16_FULL64, DPP16_FULL64.replace("#ifdef FULL64", "#if defined(FULL64) && !defined(DPP_HALF)"), 1)
            .replace(DPP8_FULL64, DPP8_FULL64.replace("#ifdef FULL64", "#if defined(FULL64) && !defined(DPP_HALF)"), 1))


import re as _re_cg
_CG_WRITE = _re_cg.compile(r"(?<![\w.\]])(s\[(\d+)\]|vcc(?:\.([xy]))?|exec(?:\.([xy]))?)\s*(?:[-+*/%|&^]|<<|>>)?=(?!=)")


def cg_written(lines):
    out = set()
    for ln in lines:
        for m in _CG_WRITE.finditer(ln):
            if m.group(2) is not None:
                out.add("s%s" % m.group(2))
            else:
                base = "vcc" if m.group(1).startswith("vcc") else "exec"
                comp = m.group(3) or m.group(4)
                if comp:
                    out.add("%s.%s" % (base, comp))
                else:
                    out.update(("%s.x" % base, "%s.y" % base))
    return out


def cg_regname(expr):
    return "s" + expr[2:-1] if expr.startswith("s[") else expr


class Unsupported(Exception):
    pass


class Inst:
    def __init__(self, code, i, enc, op, n):
        self.i, self.enc, self.op, self.n = i, enc, op, n
        self.w = code[i:i + n]
        self.name = opname(enc, op) or "%s_0x%x" % (enc, op)


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


class Conv:
    def __init__(self, code, pgm_addr=0, lds_dwords=0, stage="cs", regs=None):
        self.code = code
        self.insts = [Inst(code, *t) for t in rdna_dis.decode(code)]
        self.lines = []
        self.unsupported = collections.Counter()
        self.max_s = 0
        self.max_v = 0
        self.pgm_addr = pgm_addr
        self.lds_dwords = lds_dwords
        self.uses_lds = False
        self.act = "act"
        self.stage = stage
        self.regs = regs or {}
        self.flat_attrs = set()
        self.interp_attrs = set()
        self.need_bary = False
        self.used_attrs = set()
        self.max_param = -1
        self.exports_depth = False
        self.cg_win = _cg_switch("DSR_SC_WINCACHE")
        self.cg_typed = _cg_switch("DSR_SC_TYPEDLOAD")
        self.cg_tex = _cg_switch("DSR_SC_TEXONCE")
        self.cg_dpp = _cg_switch("DSR_SC_DPPHALF")
        self.cg_suni = _cg_switch_on("DSR_SC_SUNI")
        self.cg_shrink = _cg_switch_on("DSR_SC_SHRINK")
        self.cg_pre = _cg_switch("DSR_SC_PRERES")
        self.pre_sites = {}
        self._cur_ins = None
        self.cg_collect = None
        self.cg_plan = None
        self.cg_keys = {}
        self.cg_stats = collections.Counter()
        self.nd_mode = 0
        self.nd_tex_sites, self.nd_buf_sites, self.nd_tex_lines = {}, {}, []
        self.nd_binds, self.nd_list, self.nd_decls = {}, [], {}
        self.nd_next = {"t": 0, "u": 0, "s": 0}
        self._nd, self._nd_plain = None, False

    def literal(self, ins):
        return "0x%08xu" % ins.w[ins.n - 1]

    def s_src(self, x, ins):
        if x <= 105:
            self.max_s = max(self.max_s, x + 1)
            return "s[%d]" % x
        fixed = {106: "vcc.x", 107: "vcc.y", 124: "m0", 125: "0u", 126: "exec.x", 127: "exec.y",
                 251: "(uint)all(vcc == 0)", 252: "(uint)all(exec == 0)", 253: "(uint)scc"}
        if x in fixed: return fixed[x]
        if 128 <= x <= 192: return "%du" % (x - 128)
        if 193 <= x <= 208: return "0x%08xu" % ((-(x - 192)) & 0xFFFFFFFF)
        if x in FLOAT_INLINE: return "asuint(%s)" % FLOAT_INLINE[x]
        if x == 255: return self.literal(ins)
        raise Unsupported("scalar operand %d" % x)

    def v_src(self, x, ins):
        if x >= 256:
            self.max_v = max(self.max_v, x - 256 + 1)
            return "v[%d]" % (x - 256)
        return self.s_src(x, ins)

    def s_dst(self, x):
        if x <= 105:
            self.max_s = max(self.max_s, x + 1)
            return "s[%d]" % x
        r = {106: "vcc.x", 107: "vcc.y", 124: "m0", 126: "exec.x", 127: "exec.y", 125: "_null"}.get(x)
        if r is None: raise Unsupported("sdst %d" % x)
        return r

    def s_dst64(self, x):
        if x <= 104:
            self.max_s = max(self.max_s, x + 2)
            return ("s[%d]" % x, "s[%d]" % (x + 1))
        r = {106: ("vcc.x", "vcc.y"), 126: ("exec.x", "exec.y"), 125: ("_null", "_null")}.get(x)
        if r is None: raise Unsupported("sdst64 %d" % x)
        return r

    def s_src64(self, x, ins):
        if x <= 104:
            self.max_s = max(self.max_s, x + 2)
            return "uint2(s[%d], s[%d])" % (x, x + 1)
        if x == 106: return "vcc"
        if x == 126: return "exec"
        if x == 125: return "uint2(0u, 0u)"
        if 128 <= x <= 192: return "uint2(%du, 0u)" % (x - 128)
        if 193 <= x <= 208: return "uint2(0x%08xu, 0xffffffffu)" % ((-(x - 192)) & 0xFFFFFFFF)
        if x == 255: return "uint2(%s, 0u)" % self.literal(ins)
        if x == 253: return "uint2((uint)scc, 0u)"
        raise Unsupported("ssrc64 %d" % x)

    def set64(self, d, expr, scc=False):
        lo, hi = self.s_dst64(d)
        self.emit("{ uint2 r = %s;%s %s = r.x; %s = r.y; }" % (expr, " scc = any(r != 0);" if scc else "", lo, hi))

    def vdst(self, d):
        self.max_v = max(self.max_v, d + 1)
        return "v[%d]" % d

    def emit(self, s):
        self.lines.append("        " + s)

    def translate(self, ins):
        n, w, e = ins.name, ins.w, ins.enc
        if e == "SOPP":
            if n in ("s_waitcnt", "s_nop", "s_inst_prefetch", "s_setprio", "s_sleep", "s_barrier_hint",
                     "s_waitcnt_depctr", "s_icache_inv", "s_clause", "s_round_mode", "s_denorm_mode", "s_ttracedata",
                     "s_code_end", "s_sethalt", "s_trap", "s_incperflevel", "s_decperflevel", "s_sendmsg"):
                return
            if n == "s_barrier":
                self.emit("GroupMemoryBarrierWithGroupSync();")
                return
            if n == "s_endpgm":
                self.emit("return;")
                return
            return "branch"
        if e == "SOP1": return self.sop1(ins)
        if e == "SOP2": return self.sop2(ins)
        if e == "SOPK": return self.sopk(ins)
        if e == "SOPC": return self.sopc(ins)
        if e == "SMEM": return self.smem(ins)
        if e in ("VOP1", "VOP2", "VOPC", "VOP3"): return self.vop(ins)
        if e == "VOP3P": return self.vop3p(ins)
        if e == "MUBUF": return self.mubuf(ins)
        if e == "GLOBAL": return self.global_(ins)
        if e == "DS": return self.ds(ins)
        if e == "MIMG": return self.mimg(ins)
        if e == "EXP": return self.exp(ins)
        if e == "VINTRP": return self.vintrp(ins)
        raise Unsupported(n)

    def exp(self, ins):
        w = ins.w
        en, target, compr, done = w[0] & 0xF, (w[0] >> 4) & 0x3F, (w[0] >> 10) & 1, (w[0] >> 11) & 1
        src = [(w[1] >> (8 * k)) & 0xFF for k in range(4)]
        for r in src:
            self.max_v = max(self.max_v, r + 1)
        if self.stage == "cs":
            raise Unsupported("exp in a compute shader")
        if target == 20 or target == 9:
            if self.stage == "ps" and done:
                self.emit("if (!act) discard;")
            return
        if self.stage == "vs":
            if 12 <= target <= 15:
                if target != 12: return
                comps = ["asfloat(v[%d])" % src[k] if (en >> k) & 1 else ("1.0f" if k == 3 else "0.0f") for k in range(4)]
                self.emit("if (act) o_pos = float4(%s);" % ", ".join(comps))
                return
            if 32 <= target < 64:
                a = target - 32
                if a >= 16: raise Unsupported("param export > 15")
                self.max_param = max(self.max_param, a)
                if compr:
                    self.emit("if (act) o_a%d = float4(f16tof32(v[%d]), f16tof32(v[%d] >> 16), f16tof32(v[%d]), f16tof32(v[%d] >> 16));"
                              % (a, src[0], src[0], src[1], src[1]))
                else:
                    comps = ["asfloat(v[%d])" % src[k] if (en >> k) & 1 else "0.0f" for k in range(4)]
                    self.emit("if (act) o_a%d = float4(%s);" % (a, ", ".join(comps)))
                return
            raise Unsupported("vs export target %d" % target)
        if target <= 7:
            fmt = (self.regs.get(0x1C5, 0x4) >> (4 * target)) & 0xF
            if compr:
                if fmt == 5:
                    conv = "float4((v[%d] & 0xffff) / 65535.0f, (v[%d] >> 16) / 65535.0f, (v[%d] & 0xffff) / 65535.0f, (v[%d] >> 16) / 65535.0f)"
                elif fmt == 6:
                    conv = ("float4(max((float)(int)(v[%d] << 16) / 2147450880.0f, -1.0f), max((float)(int)(v[%d] & 0xffff0000u) / 2147450880.0f, -1.0f), "
                            "max((float)(int)(v[%d] << 16) / 2147450880.0f, -1.0f), max((float)(int)(v[%d] & 0xffff0000u) / 2147450880.0f, -1.0f))")
                elif fmt in (7, 8):
                    conv = "float4(v[%d] & 0xffff, v[%d] >> 16, v[%d] & 0xffff, v[%d] >> 16)"
                else:
                    conv = "float4(f16tof32(v[%d]), f16tof32(v[%d] >> 16), f16tof32(v[%d]), f16tof32(v[%d] >> 16))"
                expr = conv % (src[0], src[0], src[1], src[1])
                if fmt == 8:
                    iexpr = "uint4((uint)((int)(v[%d] << 16) >> 16), (uint)((int)v[%d] >> 16), (uint)((int)(v[%d] << 16) >> 16), (uint)((int)v[%d] >> 16))" % (
                        src[0], src[0], src[1], src[1])
                elif fmt == 7:
                    iexpr = "uint4(v[%d] & 0xffff, v[%d] >> 16, v[%d] & 0xffff, v[%d] >> 16)" % (src[0], src[0], src[1], src[1])
                else:
                    iexpr = "asuint(%s)" % expr
            else:
                comps = ["asfloat(v[%d])" % src[k] if (en >> k) & 1 else ("1.0f" if k == 3 else "0.0f") for k in range(4)]
                expr = "float4(%s)" % ", ".join(comps)
                icomps = ["v[%d]" % src[k] if (en >> k) & 1 else ("1u" if k == 3 else "0u") for k in range(4)]
                iexpr = "uint4(%s)" % ", ".join(icomps)
            if fmt != 0:
                self.emit("if (act) probe_rec(%du, uint2(0, 0), %s);" % (1000 + target, iexpr))
                self.emit("if (act) o_c%d = OSEL%d(%s, %s);" % (target, target, expr, iexpr))
            if done:
                self.emit("if (!act) discard;")
            return
        if target == 8:
            if en & 1:
                self.exports_depth = True
                self.emit("if (act) o_depth = asfloat(v[%d]);" % src[0])
            if en & 2:
                self.emit("if (act) o_c7 = OSEL7(float4((float)(v[%d] & 0xffu), 0.0f, 0.0f, 1.0f), uint4(v[%d] & 0xffu, 0u, 0u, 1u));" % (src[1], src[1]))
            if done:
                self.emit("if (!act) discard;")
            return
        raise Unsupported("ps export target %d" % target)

    def vintrp(self, ins):
        if self.stage != "ps": raise Unsupported("interp outside a pixel shader")
        w = ins.w[0]
        vdst, op, attr, chan = (w >> 18) & 0xFF, (w >> 16) & 3, (w >> 10) & 0x3F, (w >> 8) & 3
        if attr >= 16: raise Unsupported("interp attribute > 15")
        self.used_attrs.add(attr)
        c = "xyzw"[chan]
        if op == 2:
            self.flat_attrs.add(attr)
            sel = w & 0xFF
            if sel == 0 or sel == 1:
                self.need_bary = True
                self.emit("if (act) %s = asuint(GetAttributeAtVertex(i_a%d, %d).%s);" % (self.vdst(vdst), attr, sel + 1, c))
            else:
                self.emit("if (act) %s = asuint(GetAttributeAtVertex(i_a%d, 0).%s);" % (self.vdst(vdst), attr, c))
            return
        self.interp_attrs.add(attr)
        self.emit("if (act) %s = asuint(ia_%d.%s);" % (self.vdst(vdst), attr, c))

    def sop1(self, ins):
        n, w = ins.name, ins.w
        d, a = (w[0] >> 16) & 0x7F, w[0] & 0xFF
        S = lambda: self.s_src(a, ins)
        S64 = lambda: self.s_src64(a, ins)
        u32 = {"s_mov_b32": ("x", None), "s_not_b32": ("~x", "r != 0"), "s_brev_b32": ("reversebits(x)", None),
               "s_bcnt1_i32_b32": ("countbits(x)", "r != 0"), "s_bcnt0_i32_b32": ("32 - countbits(x)", "r != 0"),
               "s_ff1_i32_b32": ("firstbitlow(x)", None), "s_ff0_i32_b32": ("firstbitlow(~x)", None),
               "s_flbit_i32_b32": ("(x == 0 ? 0xffffffffu : 31 - firstbithigh(x))", None),
               "s_abs_i32": ("(uint)abs((int)x)", "r != 0"), "s_sext_i32_i8": ("(uint)((int)(x << 24) >> 24)", None),
               "s_sext_i32_i16": ("(uint)((int)(x << 16) >> 16)", None), "s_cmov_b32": ("scc ? x : old", None),
               "s_bitset0_b32": ("old & ~(1u << (x & 31))", None), "s_bitset1_b32": ("old | (1u << (x & 31))", None),
               "s_movk_i32": ("x", None)}
        if n in u32:
            ex, sc = u32[n]
            dst = self.s_dst(d)
            self.emit("{ uint x = %s, old = %s; uint r = %s;%s %s = r; }" % (S(), dst, ex, (" scc = %s;" % sc) if sc else "", dst))
            return
        u64 = {"s_mov_b64": ("x", False), "s_not_b64": ("~x", True), "s_brev_b64": ("reversebits(x.yx)", False),
               "s_cmov_b64": ("scc ? x : old", False), "s_wqm_b64": ("wqm(x)", True)}
        if n in u64:
            ex, sc = u64[n]
            if n == "s_wqm_b64":
                ex = "uint2(wqm32(x.x), wqm32(x.y))"
            lo, hi = self.s_dst64(d)
            self.emit("{ uint2 x = %s, old = uint2(%s, %s); uint2 r = %s;%s %s = r.x; %s = r.y; }" % (
                S64(), lo, hi, ex, " scc = any(r != 0);" if sc else "", lo, hi))
            return
        cnt64 = {"s_bcnt1_i32_b64": "countbits(x.x) + countbits(x.y)", "s_bcnt0_i32_b64": "64 - countbits(x.x) - countbits(x.y)",
                 "s_ff1_i32_b64": "(x.x ? firstbitlow(x.x) : (x.y ? 32 + firstbitlow(x.y) : 0xffffffffu))",
                 "s_flbit_i32_b64": "(x.y ? 31 - firstbithigh(x.y) : (x.x ? 63 - firstbithigh(x.x) : 0xffffffffu))"}
        if n in cnt64:
            self.emit("{ uint2 x = %s; uint r = %s; %s %s = r; }" % (S64(), cnt64[n], "scc = r != 0;" if "bcnt" in n else "", self.s_dst(d)))
            return
        if n.endswith("saveexec_b64") or n.endswith("saveexec_b32") or n.endswith("wrexec_b64") or n.endswith("wrexec_b32"):
            kind = n[2:n.index("_", 2 + n[2:].index("_") + 1) if False else None]
            core = n[2:].rsplit("_", 2)[0]
            op = {"and": "src & exec", "or": "src | exec", "xor": "src ^ exec", "andn2": "src & ~exec",
                  "orn2": "src | ~exec", "andn1": "~src & exec", "orn1": "~src | exec", "nand": "~(src & exec)",
                  "nor": "~(src | exec)", "xnor": "~(src ^ exec)"}.get(core)
            if op is None: raise Unsupported(n)
            if n.endswith("_b32"):
                d32 = self.s_dst(d)
                self.emit("{ uint2 src = uint2(%s, 0u); uint2 old = exec; exec = %s; exec.y = 0; scc = any(exec != 0); %s = %s; }"
                          % (S(), op, d32, "exec.x" if "wrexec" in n else "old.x"))
            else:
                lo, hi = self.s_dst64(d)
                self.emit("{ uint2 src = %s; uint2 old = exec; exec = %s; scc = any(exec != 0); %s = %s.x; %s = %s.y; }"
                          % (S64(), op, lo, "exec" if "wrexec" in n else "old", hi, "exec" if "wrexec" in n else "old"))
            return
        if n == "s_getpc_b64":
            lo, hi = self.s_dst64(d)
            pc = self.pgm_addr + (ins.i + 1) * 4
            self.emit("%s = 0x%08xu; %s = 0x%08xu;" % (lo, pc & 0xFFFFFFFF, hi, pc >> 32))
            return
        if n in ("s_setpc_b64", "s_swappc_b64", "s_rfe_b64"):
            raise Unsupported(n)
        raise Unsupported(n)

    def sop2(self, ins):
        n, w = ins.name, ins.w
        d, b, a = (w[0] >> 16) & 0x7F, (w[0] >> 8) & 0xFF, w[0] & 0xFF
        ops32 = {"s_add_u32": ("a + b", "(a + b) < a"), "s_sub_u32": ("a - b", "b > a"),
                 "s_add_i32": ("a + b", "(((a ^ ~b) & (a ^ r)) >> 31) != 0"), "s_sub_i32": ("a - b", "(((a ^ b) & (a ^ r)) >> 31) != 0"),
                 "s_addc_u32": ("a + b + (uint)scc", "((uint64_t)a + b + (uint)scc) > 0xffffffffull"),
                 "s_subb_u32": ("a - b - (uint)scc", "((uint64_t)b + (uint)scc) > a"),
                 "s_and_b32": ("a & b", "r != 0"), "s_or_b32": ("a | b", "r != 0"), "s_xor_b32": ("a ^ b", "r != 0"),
                 "s_andn2_b32": ("a & ~b", "r != 0"), "s_orn2_b32": ("a | ~b", "r != 0"), "s_nand_b32": ("~(a & b)", "r != 0"),
                 "s_nor_b32": ("~(a | b)", "r != 0"), "s_xnor_b32": ("~(a ^ b)", "r != 0"),
                 "s_lshl_b32": ("a << (b & 31)", "r != 0"), "s_lshr_b32": ("a >> (b & 31)", "r != 0"),
                 "s_ashr_i32": ("(uint)((int)a >> (b & 31))", "r != 0"), "s_mul_i32": ("a * b", None),
                 "s_min_u32": ("min(a, b)", "a < b"), "s_max_u32": ("max(a, b)", "a > b"),
                 "s_min_i32": ("(uint)min((int)a, (int)b)", "(int)a < (int)b"),
                 "s_max_i32": ("(uint)max((int)a, (int)b)", "(int)a > (int)b"),
                 "s_cselect_b32": ("scc ? a : b", None), "s_bfm_b32": ("((1u << (a & 31)) - 1) << (b & 31)", None),
                 "s_mul_hi_u32": ("(uint)(((uint64_t)a * b) >> 32)", None),
                 "s_mul_hi_i32": ("(uint)(((int64_t)(int)a * (int)b) >> 32)", None),
                 "s_lshl1_add_u32": ("(a << 1) + b", "r < b"), "s_lshl2_add_u32": ("(a << 2) + b", "r < b"),
                 "s_lshl3_add_u32": ("(a << 3) + b", "r < b"), "s_lshl4_add_u32": ("(a << 4) + b", "r < b"),
                 "s_absdiff_i32": ("(uint)abs((int)a - (int)b)", "r != 0"),
                 "s_bfe_u32": ("(((b >> 16) & 0x7f) == 0 ? 0u : (a >> (b & 31)) & (0xffffffffu >> (32 - min((b >> 16) & 0x7f, 32))))", "r != 0"),
                 "s_bfe_i32": ("bfe_i32(a, b & 31, min((b >> 16) & 0x7f, 32u))", "r != 0"),
                 "s_pack_ll_b32_b16": ("(a & 0xffff) | (b << 16)", None), "s_pack_lh_b32_b16": ("(a & 0xffff) | (b & 0xffff0000)", None),
                 "s_pack_hh_b32_b16": ("(a >> 16) | (b & 0xffff0000)", None)}
        if n in ops32:
            ex, sc = ops32[n]
            self.emit("{ uint a = %s, b = %s; uint r = %s;%s %s = r; }" % (
                self.s_src(a, ins), self.s_src(b, ins), ex, (" scc = %s;" % sc) if sc else "", self.s_dst(d)))
            return
        ops64 = {"s_and_b64": "x & y", "s_or_b64": "x | y", "s_xor_b64": "x ^ y", "s_andn2_b64": "x & ~y",
                 "s_orn2_b64": "x | ~y", "s_nand_b64": "~(x & y)", "s_nor_b64": "~(x | y)", "s_xnor_b64": "~(x ^ y)",
                 "s_cselect_b64": "scc ? x : y"}
        if n in ops64:
            self.emit("{ uint2 x = %s, y = %s; uint2 r = %s;%s %s }" % (
                self.s_src64(a, ins), self.s_src64(b, ins), ops64[n], "" if n == "s_cselect_b64" else " scc = any(r != 0);",
                "%s = r.x; %s = r.y;" % self.s_dst64(d)))
            return
        sh64 = {"s_lshl_b64": "x << (b & 63)", "s_lshr_b64": "x >> (b & 63)", "s_ashr_i64": "(uint64_t)((int64_t)x >> (b & 63))",
                "s_bfm_b64": "((1ull << (a.x & 63)) - 1) << (b & 63)",
                "s_bfe_u64": "(((b >> 16) & 0x7f) == 0 ? 0ull : (x >> (b & 63)) & (0xffffffffffffffffull >> (64 - min((b >> 16) & 0x7f, 64))))"}
        if n in sh64:
            lo, hi = self.s_dst64(d)
            self.emit("{ uint2 a = %s; uint64_t x = ptr(a.x, a.y); uint b = %s; uint64_t r = %s; scc = r != 0; %s = (uint)r; %s = (uint)(r >> 32); }"
                      % (self.s_src64(a, ins), self.s_src(b, ins), sh64[n], lo, hi))
            return
        raise Unsupported(n)

    def sopk(self, ins):
        n, w = ins.name, ins.w
        d, imm = (w[0] >> 16) & 0x7F, w[0] & 0xFFFF
        simm = sx(imm, 16)
        if n == "s_movk_i32":
            self.emit("%s = 0x%08xu;" % (self.s_dst(d), simm & 0xFFFFFFFF))
        elif n == "s_cmovk_i32":
            self.emit("if (scc) %s = 0x%08xu;" % (self.s_dst(d), simm & 0xFFFFFFFF))
        elif n == "s_mulk_i32":
            self.emit("%s = %s * 0x%08xu;" % (self.s_dst(d), self.s_dst(d), simm & 0xFFFFFFFF))
        elif n == "s_addk_i32":
            self.emit("{ uint a = %s, b = 0x%08xu, r = a + b; scc = (((a ^ ~b) & (a ^ r)) >> 31) != 0; %s = r; }"
                      % (self.s_dst(d), simm & 0xFFFFFFFF, self.s_dst(d)))
        elif n.startswith("s_cmpk_"):
            cmp, ty = n.split("_")[2], n.split("_")[3]
            op = {"eq": "==", "lg": "!=", "gt": ">", "ge": ">=", "lt": "<", "le": "<="}[cmp]
            if ty == "i32":
                self.emit("scc = (int)%s %s %d;" % (self.s_src(d, ins), op, simm))
            else:
                self.emit("scc = %s %s %du;" % (self.s_src(d, ins), op, imm))
        elif n == "s_getreg_b32":
            self.emit("%s = 0u;" % self.s_dst(d))
        elif n in ("s_setreg_b32", "s_setreg_imm32_b32", "s_waitcnt_vscnt", "s_waitcnt_vmcnt", "s_waitcnt_expcnt",
                   "s_waitcnt_lgkmcnt", "s_subvector_loop_begin", "s_subvector_loop_end"):
            if n.startswith("s_subvector"):
                raise Unsupported(n)
        elif n == "s_call_b64":
            raise Unsupported(n)
        else:
            raise Unsupported(n)

    def sopc(self, ins):
        n, w = ins.name, ins.w
        b, a = (w[0] >> 8) & 0xFF, w[0] & 0xFF
        p = n.split("_")
        if p[1] == "cmp":
            op = {"eq": "==", "lg": "!=", "gt": ">", "ge": ">=", "lt": "<", "le": "<="}[p[2]]
            if p[3] == "u64":
                self.emit("scc = %s(%s %s %s);" % ("all" if op == "==" else "any", self.s_src64(a, ins), op, self.s_src64(b, ins)))
            elif p[3] == "i32":
                self.emit("scc = (int)%s %s (int)%s;" % (self.s_src(a, ins), op, self.s_src(b, ins)))
            else:
                self.emit("scc = %s %s %s;" % (self.s_src(a, ins), op, self.s_src(b, ins)))
            return
        if n in ("s_bitcmp0_b32", "s_bitcmp1_b32"):
            self.emit("scc = ((%s >> (%s & 31)) & 1) %s 0;" % (self.s_src(a, ins), self.s_src(b, ins), "==" if "0" in n[8] else "!="))
            return
        if n in ("s_bitcmp0_b64", "s_bitcmp1_b64"):
            self.emit("{ uint2 x = %s; uint k = %s & 63; scc = (((k < 32 ? x.x >> k : x.y >> (k - 32))) & 1) %s 0; }"
                      % (self.s_src64(a, ins), self.s_src(b, ins), "==" if n[8] == "0" else "!="))
            return
        raise Unsupported(n)

    def smem(self, ins):
        n, w = ins.name, ins.w
        sbase = (w[0] & 0x3F) * 2
        sdata = (w[0] >> 6) & 0x7F
        off = sx(w[1] & 0x1FFFFF, 21)
        soff = (w[1] >> 25) & 0x7F
        counts = {"s_load_dword": 1, "s_load_dwordx2": 2, "s_load_dwordx4": 4, "s_load_dwordx8": 8,
                  "s_load_dwordx16": 16, "s_buffer_load_dword": 1, "s_buffer_load_dwordx2": 2,
                  "s_buffer_load_dwordx4": 4, "s_buffer_load_dwordx8": 8, "s_buffer_load_dwordx16": 16}
        if n not in counts:
            if n in ("s_dcache_inv", "s_gl1_inv", "s_dcache_wb"):
                return
            if n in ("s_memtime", "s_memrealtime"):
                self.emit("s[%d] = 0u; s[%d] = 0u;" % (sdata, sdata + 1))
                self.max_s = max(self.max_s, sdata + 2)
                return
            raise Unsupported(n)
        self.max_s = max(self.max_s, sbase + 2)
        soff_e = "" if soff == 0x7D else " + %s" % self.s_src(soff, ins)
        b0, b1 = self.s_dst(sbase), self.s_dst(sbase + 1)
        base = ("ptr(%s, %s & 0xffff)" if n.startswith("s_buffer") else "ptr(%s, %s)") % (b0, b1)
        wk = self.cg_win_site(b0, b1, n.startswith("s_buffer")) if self.cg_win else None
        if wk is not None:
            if soff_e:
                fn = "wc_win(%s, (int64_t)(%d) + (int64_t)%s, %s, a, o)" % (b0, off, soff_e[3:], wk)
            else:
                fn = "wc_win32(%s, %d, %s, a, o)" % (b0, off, wk)
            self.emit("{ uint64_t a = %s + (int64_t)(%d)%s; uint o; RWByteAddressBuffer mb = ResourceDescriptorHeap[%s];"
                      % (base, off, soff_e, fn))
        else:
            self.emit("{ uint64_t a = %s + (int64_t)(%d)%s; uint o; RWByteAddressBuffer mb = win(a, o);" % (base, off, soff_e))
        if n.startswith("s_buffer"):
            self.emit("  uint lim = ((s[%d] >> 16) & 0x3fff) ? s[%d] * ((s[%d] >> 16) & 0x3fff) : s[%d]; uint rel = (uint)(a - ptr(%s, %s & 0xffff));"
                      % (sbase + 1, sbase + 2, sbase + 1, sbase + 2, b0, b1))
            self.max_s = max(self.max_s, sbase + 4)
        for k in range(counts[n]):
            ld = "mb.Load(o + %d)" % (4 * k)
            if n.startswith("s_buffer"):
                ld = "(rel + %d <= lim ? %s : 0u)" % (4 * k + 4, ld)
            if self.cg_suni:
                ld = "WaveReadLaneFirst(%s)" % ld
            self.emit("  %s = %s;" % (self.s_dst(sdata + k), ld))
        self.emit("}")

    VOP_F2 = {"v_add_f32": "a + b", "v_sub_f32": "a - b", "v_subrev_f32": "b - a", "v_mul_f32": "a * b",
              "v_min_f32": "min(a, b)", "v_max_f32": "max(a, b)", "v_mul_legacy_f32": "((a == 0 || b == 0) ? 0.0f : a * b)",
              "v_ldexp_f32": "ldexp(a, (float)(int)B)", "v_div_fixup_f32": None}
    VOP_U2 = {"v_and_b32": "a & b", "v_or_b32": "a | b", "v_xor_b32": "a ^ b", "v_xnor_b32": "~(a ^ b)",
              "v_lshlrev_b32": "b << (a & 31)", "v_lshrrev_b32": "b >> (a & 31)", "v_ashrrev_i32": "(uint)((int)b >> (a & 31))",
              "v_add_nc_u32": "a + b", "v_sub_nc_u32": "a - b", "v_subrev_nc_u32": "b - a",
              "v_min_u32": "min(a, b)", "v_max_u32": "max(a, b)", "v_min_i32": "(uint)min((int)a, (int)b)",
              "v_max_i32": "(uint)max((int)a, (int)b)", "v_mul_u32_u24": "(a & 0xffffff) * (b & 0xffffff)",
              "v_mul_i32_i24": "(uint)(((int)(a << 8) >> 8) * ((int)(b << 8) >> 8))",
              "v_mul_hi_u32_u24": "(uint)(((uint64_t)(a & 0xffffff) * (b & 0xffffff)) >> 32)",
              "v_mul_hi_i32_i24": "(uint)(((int64_t)((int)(a << 8) >> 8) * ((int)(b << 8) >> 8)) >> 32)",
              "v_bfm_b32": "((1u << (a & 31)) - 1) << (b & 31)", "v_mul_lo_u32": "a * b", "v_mul_lo_i32": "a * b",
              "v_mul_hi_u32": "(uint)(((uint64_t)a * b) >> 32)", "v_mul_hi_i32": "(uint)(((int64_t)(int)a * (int)b) >> 32)",
              "v_bcnt_u32_b32": "countbits(a) + b", "v_cvt_pkrtz_f16_f32": "f2h(asfloat(a), true) | (f2h(asfloat(b), true) << 16)",
              "v_cvt_pknorm_u16_f32": "(uint)round(saturate(asfloat(a)) * 65535.0f) | ((uint)round(saturate(asfloat(b)) * 65535.0f) << 16)",
              "v_cvt_pknorm_i16_f32": "((uint)(int)round(clamp(asfloat(a), -1.0f, 1.0f) * 32767.0f) & 0xffff) | ((uint)(int)round(clamp(asfloat(b), -1.0f, 1.0f) * 32767.0f) << 16)",
              "v_cvt_pk_u16_u32": "min(a, 0xffffu) | (min(b, 0xffffu) << 16)",
              "v_cvt_pk_i16_i32": "((uint)clamp((int)a, -32768, 32767) & 0xffff) | ((uint)clamp((int)b, -32768, 32767) << 16)",
              "v_pack_b32_f16": "(a & 0xffff) | (b << 16)", "v_mbcnt_lo_u32_b32": "mbcnt(a, b, 1)",
              "v_mbcnt_hi_u32_b32": "mbcnt(a, b, 0)", "v_lshlrev_b16": "(b << (a & 15)) & 0xffff",
              "v_lshrrev_b16": "(b & 0xffff) >> (a & 15)",
              "v_cvt_pk_u8_f32": None}
    VOP_F1 = {"v_fract_f32": "fract_f32(a)", "v_floor_f32": "floor(a)", "v_ceil_f32": "ceil(a)", "v_trunc_f32": "trunc(a)",
              "v_rndne_f32": "round_ne(a)", "v_rcp_f32": "rcp(a)", "v_rsq_f32": "rsqrt(a)", "v_sqrt_f32": "sqrt(a)",
              "v_exp_f32": "exp2(a)", "v_log_f32": "log2(a)", "v_sin_f32": "sin(a * 6.2831853f)",
              "v_cos_f32": "cos(a * 6.2831853f)", "v_rcp_iflag_f32": "rcp(a)", "v_mov_b32": None}
    VOP_U1 = {"v_cvt_f32_u32": "asuint((float)a)", "v_cvt_f32_i32": "asuint((float)(int)a)",
              "v_cvt_u32_f32": "(uint)clamp(fa, 0.0f, 4294967040.0f)", "v_cvt_i32_f32": "(uint)(int)clamp(fa, -2147483648.0f, 2147483520.0f)",
              "v_cvt_f32_ubyte0": "asuint((float)(a & 0xff))", "v_cvt_f32_ubyte1": "asuint((float)((a >> 8) & 0xff))",
              "v_cvt_f32_ubyte2": "asuint((float)((a >> 16) & 0xff))", "v_cvt_f32_ubyte3": "asuint((float)(a >> 24))",
              "v_cvt_f16_f32": "f2h(fa, false)", "v_cvt_f32_f16": "asuint(f16tof32(a))",
              "v_cvt_flr_i32_f32": "(uint)(int)floor(fa)", "v_cvt_rpi_i32_f32": "(uint)(int)floor(fa + 0.5f)",
              "v_not_b32": "~a", "v_bfrev_b32": "reversebits(a)",
              "v_ffbh_u32": "(a == 0 ? 0xffffffffu : 31 - firstbithigh(a))", "v_ffbl_b32": "firstbitlow(a)",
              "v_ffbh_i32": "((a == 0 || a == 0xffffffffu) ? 0xffffffffu : 31 - firstbithigh((int)a))",
              "v_mov_b32": "a", "v_cvt_off_f32_i4": "asuint((float)((int)(a << 28) >> 28) / 16.0f)",
              "v_frexp_exp_i32_f32": "(fa == 0 || isinf(fa) || isnan(fa)) ? 0u : (uint)((int)((asuint(fa) >> 23) & 0xff) - 126)",
              "v_frexp_mant_f32": "(fa == 0 || isinf(fa) || isnan(fa)) ? asuint(fa) : ((asuint(fa) & 0x807fffffu) | 0x3f000000u)",
              "v_cvt_norm_i16_f16": None, "v_movreld_b32": None}
    if _cg_switch_on("DSR_SC_CVT_NAN"):
        for _k, _e in (("v_cvt_i32_f32", "fa"), ("v_cvt_flr_i32_f32", "floor(fa)"), ("v_cvt_rpi_i32_f32", "floor(fa + 0.5f)")):
            VOP_U1[_k] = "((asuint(fa) & 0x7fffffffu) > 0x7f800000u ? 0u : (uint)(int)clamp(%s, -2147483648.0f, 2147483520.0f))" % _e

    def fsrc(self, e, neg=0, abs_=0):
        s = "asfloat(%s)" % e
        if abs_: s = "abs(%s)" % s
        if neg: s = "(-%s)" % s
        return s

    def vop(self, ins):
        n, w, e = ins.name, ins.w, ins.enc
        neg = [0, 0, 0]
        abs_ = [0, 0, 0]
        clamp = omod = 0
        sdwa = None
        pre = []
        self.act = "act"
        vopc_sdst = None
        if e in ("VOP1", "VOP2", "VOPC"):
            s0 = w[0] & 0x1FF
            if e == "VOP1":
                d = (w[0] >> 17) & 0xFF
            elif e == "VOP2":
                d = (w[0] >> 17) & 0xFF
            else:
                d = None
            v1 = 256 + ((w[0] >> 9) & 0xFF)
            if s0 == 0xF9:
                x = w[1]
                src0 = x & 0xFF
                sdwa = dict(dst_sel=(x >> 8) & 7, dst_unused=(x >> 11) & 3)
                if e != "VOPC":
                    clamp = (x >> 13) & 1
                    omod = (x >> 14) & 3
                else:
                    if (x >> 15) & 1:
                        vopc_sdst = (x >> 8) & 0x7F
                    sdwa = None
                s0e = self.s_src(src0, ins) if (x >> 23) & 1 else self.v_src(256 + src0, ins)
                s1e = self.s_src(v1 - 256, ins) if (x >> 31) & 1 else self.v_src(v1, ins)
                sel0, sext0, sel1, sext1 = (x >> 16) & 7, (x >> 19) & 1, (x >> 24) & 7, (x >> 27) & 1
                neg[0], abs_[0], neg[1], abs_[1] = (x >> 20) & 1, (x >> 21) & 1, (x >> 28) & 1, (x >> 29) & 1
                srcs = ["sdwa_sel(%s, %d, %s)" % (s0e, sel0, "true" if sext0 else "false") if sel0 != 6 else s0e,
                        "sdwa_sel(%s, %d, %s)" % (s1e, sel1, "true" if sext1 else "false") if sel1 != 6 else s1e]
            elif s0 == 0xFA:
                x = w[1]
                src0 = 256 + (x & 0xFF)
                ctrl, fi, bc = (x >> 8) & 0x1FF, (x >> 18) & 1, (x >> 19) & 1
                neg[0], abs_[0], neg[1], abs_[1] = (x >> 20) & 1, (x >> 21) & 1, (x >> 22) & 1, (x >> 23) & 1
                bank, row = (x >> 24) & 0xF, (x >> 28) & 0xF
                pre.append("bool wr; uint dsrc = dpp16(%s, 0x%x, %s, %s, 0x%x, 0x%x, exec, wr); bool actd = act && wr;"
                           % (self.v_src(src0, ins), ctrl, "true" if bc else "false", "true" if fi else "false", row, bank))
                srcs = ["dsrc", self.v_src(v1, ins)]
                self.act = "actd"
            elif s0 in (0xE9, 0xEA):
                x = w[1]
                pre.append("bool wr; uint dsrc = dpp8(%s, 0x%06xu, %s, exec, wr); bool actd = act && wr;"
                           % (self.v_src(256 + (x & 0xFF), ins), x >> 8, "true" if s0 == 0xEA else "false"))
                srcs = ["dsrc", self.v_src(v1, ins)]
                self.act = "actd"
            else:
                srcs = [self.v_src(s0, ins), self.v_src(v1, ins)]
            if e == "VOP1":
                srcs = srcs[:1]
            srcs.append("0u")
        else:
            d = w[0] & 0xFF
            absm = (w[0] >> 8) & 7
            clamp = (w[0] >> 15) & 1
            negm = (w[1] >> 29) & 7
            omod = (w[1] >> 27) & 3
            srcs = [self.v_src(w[1] & 0x1FF, ins), self.v_src((w[1] >> 9) & 0x1FF, ins), self.v_src((w[1] >> 18) & 0x1FF, ins)]
            neg = [(negm >> k) & 1 for k in range(3)]
            abs_ = [(absm >> k) & 1 for k in range(3)]
            if n.endswith("_e64"):
                n = n[:-4]
        if pre:
            self.emit("{ " + " ".join(pre))
        try:
            self.vop_body(ins, n, e, d, srcs, neg, abs_, clamp, omod, sdwa, vopc_sdst)
        finally:
            if pre:
                self.emit("}")
            self.act = "act"

    def vop_body(self, ins, n, e, d, srcs, neg, abs_, clamp, omod, sdwa, vopc_sdst):
        w = ins.w
        F = lambda k: self.fsrc(srcs[k], neg[k], abs_[k])
        act = self.act

        def vset(expr):
            dst = self.vdst(d)
            if sdwa and sdwa["dst_sel"] != 6:
                expr = "sdwa_dst(%s, %s, %d, %d)" % (dst, expr, sdwa["dst_sel"], sdwa["dst_unused"])
            self.emit("if (%s) %s = %s;" % (act, dst, expr))

        def fout(expr):
            if omod:
                expr = "(%s) * %s" % (expr, {1: "2.0f", 2: "4.0f", 3: "0.5f"}[omod])
            if clamp:
                expr = "saturate(%s)" % expr
            vset("asuint(%s)" % expr)

        def int_mods():
            if omod and e == "VOP3":
                raise Unsupported("omod on integer op")

        def ab(expr):
            return expr

        if n.startswith("v_cmp_") or n.startswith("v_cmpx_"):
            p = n.split("_")
            op, ty = p[2], p[3]
            if ty in ("f32", "f16", "f64"):
                if ty == "f64": raise Unsupported(n)
                if ty == "f16":
                    A = "f16tof32(%s)" % srcs[0]
                    B = "f16tof32(%s)" % srcs[1]
                    if abs_[0]: A = "abs(%s)" % A
                    if neg[0]: A = "(-%s)" % A
                    if abs_[1]: B = "abs(%s)" % B
                    if neg[1]: B = "(-%s)" % B
                else:
                    A, B = F(0), F(1)
                decl = "float"
            elif ty in ("u32", "i32"):
                A, B, decl = srcs[0], srcs[1], "int" if ty == "i32" else "uint"
                if ty == "i32": A, B = "(int)" + A, "(int)" + B
            else:
                raise Unsupported(n)
            if op == "class":
                cond = "fclass(A, B)"
                decl = None
                self.emit("{ float A = %s; uint B = %s;" % (F(0), srcs[1]))
            else:
                if op == "f": cond = "false"
                elif op in ("t", "tru"): cond = "true"
                elif op == "o": cond = "!isnan(A) && !isnan(B)"
                elif op == "u": cond = "isnan(A) || isnan(B)"
                elif op in NOT_CMP: cond = "!(A %s B)" % NOT_CMP[op]
                elif op in CMP_SYM: cond = "A %s B" % CMP_SYM[op]
                else: raise Unsupported(n)
                self.emit("{ %s A = %s; %s B = %s;" % (decl, A, decl, B))
            self.emit("  uint2 m = ballot(%s && (%s));" % (act, cond))
            if n.startswith("v_cmpx"):
                self.emit("  exec = m;")
            if e == "VOP3":
                if d != 125:
                    lo, hi = self.s_dst64(d)
                    self.emit("  %s = m.x; %s = m.y;" % (lo, hi))
            elif vopc_sdst is not None:
                lo, hi = self.s_dst64(vopc_sdst)
                self.emit("  %s = m.x; %s = m.y;" % (lo, hi))
            elif not n.startswith("v_cmpx") or True:
                if not n.startswith("v_cmpx"):
                    self.emit("  vcc = m;")
            self.emit("}")
            return
        if n in self.VOP_F2 and self.VOP_F2[n]:
            ex = self.VOP_F2[n]
            self.emit("{ float a = %s, b = %s; uint B = %s;" % (F(0), F(1), srcs[1]))
            fout(ex)
            self.emit("}")
            return
        if n in self.VOP_F1 and self.VOP_F1[n]:
            self.emit("{ float a = %s;" % F(0))
            fout(self.VOP_F1[n])
            self.emit("}")
            return
        def MA(x, y, z):
            if self.stage == "vs" and "fma" not in n:
                return "(%s * %s + %s)" % (x, y, z)
            return "mad(%s, %s, %s)" % (x, y, z)
        if n in ("v_mac_f32", "v_fmac_f32"):
            self.emit("{ float a = %s, b = %s, c = asfloat(%s);" % (F(0), F(1), self.vdst(d)))
            fout(MA("a", "b", "c"))
            self.emit("}")
            return
        if n in ("v_mad_f32", "v_fma_f32", "v_mad_legacy_f32", "v_fma_legacy_f32"):
            self.emit("{ float a = %s, b = %s, c = %s;" % (F(0), F(1), F(2)))
            fout(MA("a", "b", "c") if "legacy" not in n else "((a == 0 || b == 0) ? c : %s)" % MA("a", "b", "c"))
            self.emit("}")
            return
        if n in ("v_madmk_f32", "v_fmamk_f32"):
            self.emit("{ float a = %s, b = %s;" % (F(0), F(1)))
            fout(MA("a", "asfloat(%s)" % self.literal(ins), "b"))
            self.emit("}")
            return
        if n in ("v_madak_f32", "v_fmaak_f32"):
            self.emit("{ float a = %s, b = %s;" % (F(0), F(1)))
            fout(MA("a", "b", "asfloat(%s)" % self.literal(ins)))
            self.emit("}")
            return
        if n in ("v_min3_f32", "v_max3_f32", "v_med3_f32", "v_cubeid_f32", "v_cubesc_f32", "v_cubetc_f32", "v_cubema_f32",
                 "v_div_fixup_f32", "v_div_fmas_f32", "v_lerp_u8"):
            if n in ("v_lerp_u8",): raise Unsupported(n)
            ex = {"v_min3_f32": "min(min(a, b), c)", "v_max3_f32": "max(max(a, b), c)",
                  "v_med3_f32": "med3_f32(a, b, c)", "v_cubeid_f32": "cube_id(a, b, c)",
                  "v_cubesc_f32": "cube_sc(a, b, c)", "v_cubetc_f32": "cube_tc(a, b, c)", "v_cubema_f32": "cube_ma(a, b, c)",
                  "v_div_fixup_f32": "(b / c)", "v_div_fmas_f32": "mad(a, b, c)"}[n]
            self.emit("{ float a = %s, b = %s, c = %s;" % (F(0), F(1), F(2)))
            fout(ex)
            self.emit("}")
            return
        if n == "v_div_scale_f32":
            sd = (w[0] >> 8) & 0x7F
            self.emit("{ float a = %s;" % F(0))
            vset("asuint(a)")
            lo, hi = self.s_dst64(sd)
            self.emit("  %s = 0u; %s = 0u; }" % (lo, hi))
            return
        if n in self.VOP_U2 and self.VOP_U2[n]:
            int_mods()
            self.emit("{ uint a = %s, b = %s;" % (srcs[0], srcs[1]))
            vset(self.VOP_U2[n])
            self.emit("}")
            return
        if n in self.VOP_U1 and self.VOP_U1[n]:
            int_mods()
            self.emit("{ uint a = %s; float fa = %s;" % (srcs[0], F(0)))
            ex = self.VOP_U1[n]
            if n == "v_mov_b32" and (neg[0] or abs_[0]):
                ex = "asuint(fa)"
            if clamp and ex.startswith("asuint("):
                ex = "asuint(saturate(asfloat(%s)))" % ex
            vset(ex)
            self.emit("}")
            return
        tri = {"v_lshl_add_u32": "(a << (b & 31)) + c", "v_add_lshl_u32": "(a + b) << (c & 31)",
               "v_lshl_or_b32": "(a << (b & 31)) | c", "v_and_or_b32": "(a & b) | c", "v_or3_b32": "a | b | c",
               "v_xad_u32": "(a ^ b) + c", "v_add3_u32": "a + b + c", "v_xor3_b32": "a ^ b ^ c",
               "v_mad_u32_u24": "(a & 0xffffff) * (b & 0xffffff) + c",
               "v_mad_i32_i24": "(uint)(((int)(a << 8) >> 8) * ((int)(b << 8) >> 8) + (int)c)",
               "v_bfi_b32": "(a & b) | (~a & c)", "v_alignbit_b32": "(uint)(ptr(b, a) >> (c & 31))",
               "v_alignbyte_b32": "(uint)(ptr(b, a) >> ((c & 3) * 8))",
               "v_bfe_u32": "((c & 31) == 0 ? 0u : (a >> (b & 31)) & (0xffffffffu >> (32 - (c & 31))))",
               "v_bfe_i32": "bfe_i32(a, b & 31, c & 31)",
               "v_min3_u32": "min(min(a, b), c)", "v_max3_u32": "max(max(a, b), c)",
               "v_min3_i32": "(uint)min(min((int)a, (int)b), (int)c)", "v_max3_i32": "(uint)max(max((int)a, (int)b), (int)c)",
               "v_med3_u32": "max(min(a, b), min(max(a, b), c))",
               "v_med3_i32": "(uint)max(min((int)a, (int)b), min(max((int)a, (int)b), (int)c))",
               "v_sad_u32": "(a > b ? a - b : b - a) + c", "v_sad_u8": "sad8(a, b) + c",
               "v_cvt_pk_u8_f32": "(c & ~(0xffu << ((b & 3) * 8))) | ((uint)clamp(round(asfloat(a)), 0.0f, 255.0f) << ((b & 3) * 8))",
               "v_perm_b32": "perm_b32(a, b, c)", "v_lshl_add_u64": None}
        if n in tri and tri[n]:
            int_mods()
            self.emit("{ uint a = %s, b = %s, c = %s;" % tuple(srcs[:3]))
            vset(tri[n])
            self.emit("}")
            return
        if n == "v_cndmask_b32":
            m = self.s_src64((w[1] >> 18) & 0x1FF, ins) if e == "VOP3" else "vcc"
            if any(neg[:2]) or any(abs_[:2]):
                self.emit("{ uint a = asuint(%s), b = asuint(%s);" % (F(0), F(1)))
            else:
                self.emit("{ uint a = %s, b = %s;" % (srcs[0], srcs[1]))
            vset("lane_on(%s) ? b : a" % m)
            self.emit("}")
            return
        carry = {"v_add_co_u32": ("a + b", 0, None), "v_sub_co_u32": ("a - b", 1, None), "v_subrev_co_u32": ("b - a", 2, None),
                 "v_add_co_ci_u32": ("a + b + ci", 0, True), "v_sub_co_ci_u32": ("a - b - ci", 1, True),
                 "v_subrev_co_ci_u32": ("b - a - ci", 2, True)}
        if n in carry:
            ex, kind, has_ci = carry[n]
            if e == "VOP3":
                sd = (w[0] >> 8) & 0x7F
                cin = self.s_src64((w[1] >> 18) & 0x1FF, ins) if has_ci else None
            else:
                sd, cin = 106, ("vcc" if has_ci else None)
            co = {0: "(uint64_t)a + b + ci > 0xffffffffull", 1: "(uint64_t)b + ci > a", 2: "(uint64_t)a + ci > b"}[kind]
            self.emit("{ uint a = %s, b = %s, ci = %s; uint r = %s; uint2 m = ballot(%s && (%s));"
                      % (srcs[0], srcs[1], ("(uint)lane_on(%s)" % cin) if cin else "0u", ex, act, co))
            vset("r")
            if sd != 125:
                lo, hi = self.s_dst64(sd)
                self.emit("  %s = m.x; %s = m.y;" % (lo, hi))
            self.emit("}")
            return
        if n in ("v_mad_u64_u32", "v_mad_i64_i32"):
            sd = (w[0] >> 8) & 0x7F
            self.max_v = max(self.max_v, d + 2)
            cast = "(uint64_t)a * b" if n == "v_mad_u64_u32" else "(uint64_t)((int64_t)(int)a * (int)b)"
            self.emit("{ uint a = %s, b = %s; uint64_t c = ptr(%s, %s); uint64_t r = %s + c; uint2 m = ballot(%s && r < c);"
                      % (srcs[0], srcs[1], srcs[2], self.hi_of(srcs[2]), cast, act))
            self.emit("  if (%s) { v[%d] = (uint)r; v[%d] = (uint)(r >> 32); }" % (act, d, d + 1))
            if sd != 125:
                lo, hi = self.s_dst64(sd)
                self.emit("  %s = m.x; %s = m.y;" % (lo, hi))
            self.emit("}")
            return
        sh64 = {"v_lshlrev_b64": "x << (a & 63)", "v_lshrrev_b64": "x >> (a & 63)", "v_ashrrev_i64": "(uint64_t)((int64_t)x >> (a & 63))"}
        if n in sh64:
            self.max_v = max(self.max_v, d + 2)
            self.emit("{ uint a = %s; uint64_t x = ptr(%s, %s); uint64_t r = %s; if (%s) { v[%d] = (uint)r; v[%d] = (uint)(r >> 32); } }"
                      % (srcs[0], srcs[1], self.hi_of(srcs[1]), sh64[n], act, d, d + 1))
            return
        if n == "v_readfirstlane_b32":
            self.emit("%s = first_active(%s, act);" % (self.s_dst(d), srcs[0]))
            return
        if n == "v_readlane_b32":
            self.emit("%s = read_lane(%s, %s & 63);" % (self.s_dst(d), srcs[0], srcs[1]))
            return
        if n == "v_writelane_b32":
            self.emit("if (L == (%s & 63)) %s = %s;" % (srcs[1], self.vdst(d), srcs[0]))
            return
        if n in ("v_permlane16_b32", "v_permlanex16_b32"):
            x = "^ 16" if "x16" in n else ""
            self.emit("{ uint r = L & 15; uint sel = r < 8 ? ((%s >> (r * 4)) & 15) : ((%s >> ((r - 8) * 4)) & 15);" % (srcs[1], srcs[2]))
            self.emit("  uint src = ((L & ~15u) %s) | sel; uint val = read_lane(%s, src);" % (x, self.vdst(d) if False else srcs[0]))
            self.emit("  if (%s) %s = val; }" % (act, self.vdst(d)))
            return
        if n in ("v_movrels_b32", "v_movreld_b32", "v_movrelsd_b32", "v_movrelsd_2_b32"):
            if not srcs[0].startswith("v["): raise Unsupported(n + " non-VGPR source")
            sreg = int(srcs[0][2:-1])
            self.max_v = max(self.max_v, 256)
            src = "v[min(%d + m0, 255u)]" % sreg if n != "v_movreld_b32" else srcs[0]
            dst = ("v[min(%d + m0, 255u)]" % d) if n in ("v_movreld_b32", "v_movrelsd_b32", "v_movrelsd_2_b32") else self.vdst(d)
            self.emit("{ uint val = %s; if (%s) %s = val; }" % (src, act, dst))
            return
        u16 = {"v_add_nc_u16": "(a + b) & 0xffff", "v_sub_nc_u16": "(a - b) & 0xffff", "v_mul_lo_u16": "(a * b) & 0xffff",
               "v_lshlrev_b16": "(b << (a & 15)) & 0xffff", "v_lshrrev_b16": "(b & 0xffff) >> (a & 15)",
               "v_ashrrev_i16": "(uint)((int)(b << 16) >> (16 + (a & 15))) & 0xffff",
               "v_max_u16": "max(a & 0xffff, b & 0xffff)", "v_min_u16": "min(a & 0xffff, b & 0xffff)"}
        if n in u16:
            if (e == "VOP3" and ((w[0] >> 11) & 0xF)) or sdwa: raise Unsupported(n + " op_sel")
            self.emit("{ uint a = %s, b = %s;" % (srcs[0], srcs[1]))
            vset(u16[n])
            self.emit("}")
            return
        if n in ("v_nop", "v_pipeflush"):
            return
        raise Unsupported(n)

    def vop3p(self, ins):
        n, w = ins.name, ins.w
        d = w[0] & 0xFF
        neg_hi, op_sel, clamp = (w[0] >> 8) & 7, (w[0] >> 11) & 7, (w[0] >> 15) & 1
        op_sel_hi = ((w[1] >> 27) & 3) | (((w[0] >> 14) & 1) << 2)
        negm = (w[1] >> 29) & 7
        srcs = [self.v_src(w[1] & 0x1FF, ins), self.v_src((w[1] >> 9) & 0x1FF, ins), self.v_src((w[1] >> 18) & 0x1FF, ins)]
        if n in ("v_fma_mix_f32", "v_fma_mixlo_f16", "v_fma_mixhi_f16"):
            fs = []
            for k in range(3):
                if (op_sel_hi >> k) & 1:
                    x = "f16tof32(%s >> %d)" % (srcs[k], 16 if (op_sel >> k) & 1 else 0)
                else:
                    x = "asfloat(%s)" % srcs[k]
                if (neg_hi >> k) & 1: x = "abs(%s)" % x
                if (negm >> k) & 1: x = "(-%s)" % x
                fs.append(x)
            r = "mad(%s, %s, %s)" % tuple(fs)
            if clamp: r = "saturate(%s)" % r
            dst = self.vdst(d)
            if n == "v_fma_mix_f32":
                self.emit("if (act) %s = asuint(%s);" % (dst, r))
            elif n == "v_fma_mixlo_f16":
                self.emit("if (act) %s = (%s & 0xffff0000u) | f2h(%s, false);" % (dst, dst, r))
            else:
                self.emit("if (act) %s = (%s & 0xffffu) | (f2h(%s, false) << 16);" % (dst, dst, r))
            return
        raise Unsupported(n)

    def hi_of(self, e):
        if e.startswith("v[") or e.startswith("s["):
            k = int(e[2:-1])
            if e[0] == "v": self.max_v = max(self.max_v, k + 2)
            else: self.max_s = max(self.max_s, k + 2)
            return "%s[%d]" % (e[0], k + 1)
        if e == "vcc.x": return "vcc.y"
        if e == "exec.x": return "exec.y"
        return "0u"

    def mubuf_addr(self, w, ins):
        off = w[0] & 0xFFF
        offen, idxen = (w[0] >> 12) & 1, (w[0] >> 13) & 1
        vaddr, srsrc, soff = w[1] & 0xFF, ((w[1] >> 16) & 0x1F) * 4, (w[1] >> 24) & 0xFF
        self.max_s = max(self.max_s, srsrc + 4)
        idx = ("v[%d]" % vaddr) if idxen else "0u"
        voff = ("v[%d]" % (vaddr + idxen)) if offen else "0u"
        if offen or idxen: self.max_v = max(self.max_v, vaddr + idxen + offen)
        vs = "uint4(s[%d], s[%d], s[%d], s[%d])" % (srsrc, srsrc + 1, srsrc + 2, srsrc + 3)
        a = ("ptr(s[%d], s[%d] & 0xffff) + (uint64_t)%s * ((s[%d] >> 16) & 0x3fff) + %s + %s + %du"
             % (srsrc, srsrc + 1, idx, srsrc + 1, voff, self.s_src(soff, ins), off))
        return a, vs, idx, "(%s + %du)" % (voff, off)

    ATOMS = {"add": 0, "sub": 1, "smin": 2, "umin": 3, "smax": 4, "umax": 5, "and": 6, "or": 7, "xor": 8,
             "swap": 9, "cmpswap": 10, "inc": 11, "dec": 12}

    def mubuf_cg(self, ins, kind, what, nc, vdata, vs, bidx, boff):
        w = ins.w
        off = w[0] & 0xFFF
        offen, idxen = (w[0] >> 12) & 1, (w[0] >> 13) & 1
        vaddr, srsrc, soff = w[1] & 0xFF, ((w[1] >> 16) & 0x1F) * 4, (w[1] >> 24) & 0xFF
        idx = ("v[%d]" % vaddr) if idxen else "0u"
        voff = ("v[%d]" % (vaddr + idxen)) if offen else "0u"
        typed = self.cg_typed and kind == "load" and what.startswith("format")
        if not (typed or what.startswith("dword")):
            return False
        wk = self.cg_win_site("s[%d]" % srsrc, "s[%d]" % (srsrc + 1), True) if self.cg_win else None
        if wk is None and not typed:
            return False
        wd = "(uint64_t)%s * ((s[%d] >> 16) & 0x3fff) + %s + %s + %du" % (idx, srsrc + 1, voff, self.s_src(soff, ins), off)
        self.emit("if (act) { uint64_t wd = %s; uint64_t a = ptr(s[%d], s[%d] & 0xffff) + wd; uint4 vs = %s; uint bi = %s, bo = %s; uint o;"
                  % (wd, srsrc, srsrc + 1, vs, bidx, boff))
        if typed:
            self.cg_stats["typed_loads"] += 1
            e = ("wc_key(s[%d], (int64_t)wd, %s, a)" % (srsrc, wk)) if wk is not None else "win_key(a)"
            self.emit("  uint4 r = uint4(0u, 0u, 0u, 0u); if (buf_in(vs, bi, bo, 4)) r = fmt_load_n(vs, a, %s, %du);" % (e, nc))
            for k in range(nc):
                self.emit("  %s = r.%s;" % (self.vdst(vdata + k), "xyzw"[k]))
            self.emit("}")
            return True
        self.emit("  RWByteAddressBuffer mb = ResourceDescriptorHeap[wc_win(s[%d], (int64_t)wd, %s, a, o)];" % (srsrc, wk))
        for k in range(nc):
            dst = self.vdst(vdata + k)
            chk = "buf_in(vs, bi, bo, %d)" % (4 * k + 4)
            if kind == "load":
                self.emit("  %s = %s ? mb.Load(o + %d) : 0u;" % (dst, chk, 4 * k))
            else:
                self.emit("  if (%s) { mb.Store(o + %d, %s); mark_dirty(a + %d); }" % (chk, 4 * k, dst, 4 * k))
        self.emit("}")
        return True

    ND_MAX = {"t": 64, "u": 32, "s": 16}
    ND_DW = {"dword": 1, "dwordx2": 2, "dwordx3": 3, "dwordx4": 4}
    ND_FMT = {"format_x": 1, "format_xy": 2, "format_xyz": 3, "format_xyzw": 4}

    def nd_count(self, fam, what):
        if self.cg_collect is None:
            self.cg_stats["nd_%s_%s" % (fam, what)] += 1

    def nd_bind(self, key, cls, view, usage, use, src, htype):
        b = self.nd_binds.get(key)
        if b is not None:
            return b
        if self.nd_next[cls] >= self.ND_MAX[cls]:
            return None
        b = {"b": len(self.nd_list), "reg": "%s%d" % (cls, self.nd_next[cls]), "cls": cls, "view": view,
             "usage": usage, "use": use, "src": src, "type": htype}
        self.nd_next[cls] += 1
        self.nd_binds[key] = b
        self.nd_list.append(b)
        return b

    def nd_add_decls(self, decls):
        for name, d in decls.items():
            if self.nd_decls.get(name, d) != d:
                return False
        self.nd_decls.update(decls)
        return True

    def nd_info(self):
        out = ["ndmode=%d" % self.nd_mode]
        for b in self.nd_list:
            reg = b["reg"]
            if b["view"] in ("tex", "rwtex"):
                fmt = "fui" if ("nd_%s_u" % reg) in self.nd_decls or ("nd_%s_i" % reg) in self.nd_decls else "f"
            else:
                fmt = {"typedbuf": "fui", "rawbuf": "raw"}.get(b["view"], "-")
            out.append("nd=%d;%s;%s;%d;%d;%s;%s;%s" % (b["b"], reg, b["view"], b["usage"], b["use"], fmt, b["type"], b["src"]))
        return out

    def nd_mimg_plan(self, ins):
        n = ins.name
        if not self.nd_mode or not n.startswith("image_"):
            return None
        if n.startswith("image_atomic_"):
            self.nd_count("img", "kept_atomic")
            return None
        if n == "image_store_mip":
            self.nd_count("img", "kept_store_mip")
            return None
        if n.startswith(("image_sample", "image_gather4")) or n == "image_get_lod":
            need = ("tex", "smp")
        elif n in ("image_load", "image_load_mip", "image_get_resinfo", "image_store"):
            need = ("tex",)
        else:
            self.nd_count("img", "kept_other")
            return None
        st = self.nd_tex_sites.get(ins.i, {})
        if any(k not in st for k in need):
            self.nd_count("img", "kept_dynamic")
            return None
        binds = {}
        for kind in need:
            k = st[kind]
            usage_s, src = self.nd_tex_lines[k][4:].split(";", 1)
            usage = int(usage_s)
            if kind == "tex":
                uav = bool(usage & 0x10)
                ty = (self.UAV_T if uav else self.SRV_T)[usage & 7]
                if ty is None:
                    self.nd_count("img", "kept_other")
                    return None
                b = self.nd_bind(("tex", k), "u" if uav else "t", "rwtex" if uav else "tex", usage, k, src, ty)
            else:
                cmp = bool(usage & 0x40)
                b = self.nd_bind(("smp", k), "s", "cmpsmp" if cmp else "smp", usage, k, src,
                                 "SamplerComparisonState" if cmp else "SamplerState")
            if b is None:
                self.nd_count("img", "kept_limit")
                return None
            binds["t" if kind == "tex" else "s"] = b
        return binds

    def nd_rewrite(self, lines, binds):
        import re as _re
        decls = {}

        def rep_t(m):
            ty, el = m.group(1), m.group(2)
            b = binds.get("t")
            if b is None or ty != b["type"] or ty.startswith("RW") != (b["cls"] == "u") or el not in ("float4", "uint4", "int4"):
                raise _NdAbort()
            sfx, space = {"float4": ("", 1), "uint4": ("_u", 2), "int4": ("_i", 3)}[el]
            name = "nd_%s%s" % (b["reg"], sfx)
            decls[name] = "%s<%s> %s : register(%s, space%d);" % (ty, el, name, b["reg"], space)
            return "%s<%s> t = %s" % (ty, el, name)

        def rep_s(m):
            b = binds.get("s")
            if b is None or m.group(1) != b["type"]:
                raise _NdAbort()
            name = "nd_%s" % b["reg"]
            decls[name] = "%s %s : register(%s, space1);" % (b["type"], name, b["reg"])
            return "%s sm = %s" % (m.group(1), name)
        try:
            out = []
            for ln in lines:
                ln = _re.sub(r"\b(\w+)<(\w+)> t = ResourceDescriptorHeap\[T\.x\]", rep_t, ln)
                ln = _re.sub(r"\b(SamplerState|SamplerComparisonState) sm = SamplerDescriptorHeap\[S\]", rep_s, ln)
                if "DescriptorHeap[" in ln:
                    raise _NdAbort()
                out.append(ln)
        except _NdAbort:
            return None
        if not self.nd_add_decls(decls):
            return None
        return out

    def nd_wrap(self, start, native, cond):
        old = self.lines[start:]
        del self.lines[start:]
        self.emit("[branch] if (%s) {" % cond)
        self.lines.extend("    " + x for x in native)
        self.emit("} else {")
        self.lines.extend("    " + x for x in old)
        self.emit("}")

    def mimg(self, ins):
        binds = self.nd_mimg_plan(ins)
        if binds is None:
            return self.mimg_body(ins)
        start = len(self.lines)
        try:
            self._nd, self._nd_plain = binds, True
            self.mimg_body(ins)
            self._nd = None
            native = self.nd_rewrite(self.lines[start:], binds)
            del self.lines[start:]
            if native is None:
                self.nd_count("img", "kept_rewrite")
                self._nd_plain = False
                return self.mimg_body(ins)
            if self.nd_mode == 2:
                self.lines.extend(native)
            else:
                w = ins.w
                srsrc, ssamp = ((w[1] >> 16) & 0x1F) * 4, ((w[1] >> 21) & 0x1F) * 4
                conds = ["nd_ok8(%du, uint4(s[%d], s[%d], s[%d], s[%d]), uint4(s[%d], s[%d], s[%d], s[%d]))"
                         % ((binds["t"]["b"],) + tuple(range(srsrc, srsrc + 8)))]
                if "s" in binds:
                    conds.append("nd_ok4(%du, uint4(s[%d], s[%d], s[%d], s[%d]))" % ((binds["s"]["b"],) + tuple(range(ssamp, ssamp + 4))))
                self.mimg_body(ins)
                self.nd_wrap(start, native, " && ".join(conds))
            self.nd_count("img", "conv")
        except BaseException:
            del self.lines[start:]
            raise
        finally:
            self._nd, self._nd_plain = None, False

    def nd_mubuf_plan(self, ins):
        n = ins.name
        if not self.nd_mode or not n.startswith("buffer_") or n.endswith("_inv"):
            return None
        p = n.split("_", 2)
        if len(p) == 3 and p[1] in ("load", "store") and p[2] in self.ND_DW:
            view, ty = "rawbuf", "RWByteAddressBuffer"
        elif len(p) == 3 and p[1] == "load" and p[2] in self.ND_FMT:
            view, ty = "typedbuf", "RWBuffer"
        else:
            self.nd_count("buf", "kept_atomic" if p[1] == "atomic" else "kept_format_store" if p[2].startswith("format")
                          else "kept_subdword")
            return None
        src = self.nd_buf_sites.get(ins.i)
        if src is None:
            self.nd_count("buf", "kept_dynamic")
            return None
        b = self.nd_bind((view, src), "u", view, 0, -1, src, ty)
        if b is None:
            self.nd_count("buf", "kept_limit")
            return None
        return b, p[1], p[2]

    def nd_mubuf_native(self, ins, b, kind, what):
        w = ins.w
        a, vs, bidx, boff = self.mubuf_addr(w, ins)
        off = w[0] & 0xFFF
        offen, idxen = (w[0] >> 12) & 1, (w[0] >> 13) & 1
        vaddr, srsrc, soff = w[1] & 0xFF, ((w[1] >> 16) & 0x1F) * 4, (w[1] >> 24) & 0xFF
        vdata = (w[1] >> 8) & 0xFF
        idx = ("v[%d]" % vaddr) if idxen else "0u"
        voff = ("v[%d]" % (vaddr + idxen)) if offen else "0u"
        rel = "(%s * ((s[%d] >> 16) & 0x3fff) + %s + %s + %du)" % (idx, srsrc + 1, voff, self.s_src(soff, ins), off)
        reg = b["reg"]
        if b["view"] == "rawbuf":
            name = "nd_%s" % reg
            if not self.nd_add_decls({name: "RWByteAddressBuffer %s : register(%s, space1);" % (name, reg)}):
                raise _NdAbort()
            self.emit("if (act) { uint4 vs = %s; uint bi = %s, bo = %s; uint o = ((s[%d] & 3u) + %s) & ~3u;%s"
                      % (vs, bidx, boff, srsrc, rel, (" uint64_t a = %s;" % a) if kind == "store" else ""))
            for k in range(self.ND_DW[what]):
                dst = self.vdst(vdata + k)
                chk = "buf_in(vs, bi, bo, %d)" % (4 * k + 4)
                if kind == "load":
                    self.emit("  %s = %s ? %s.Load(o + %d) : 0u;" % (dst, chk, name, 4 * k))
                else:
                    self.emit("  if (%s) { %s.Store(o + %d, %s); mark_dirty(a + %d); }" % (chk, name, 4 * k, dst, 4 * k))
            self.emit("}")
            return
        nc = self.ND_FMT[what]
        names = ["nd_%s" % reg, "nd_%s_u" % reg, "nd_%s_i" % reg]
        if not self.nd_add_decls(dict((nm, "RWBuffer<%s> %s : register(%s, space%d);" % (el, nm, reg, sp))
                                      for nm, el, sp in zip(names, ("float4", "uint4", "int4"), (1, 2, 3)))):
            raise _NdAbort()
        self.emit("if (act) { uint4 vs = %s; uint bi = %s, bo = %s; uint rel = %s; uint st = nd_state(%du), eb = nd_eb(%du);"
                  " uint4 r = uint4(0u, 0u, 0u, 0u);" % (vs, bidx, boff, rel, b["b"], b["b"]))
        self.emit("  [branch] if (st <= 2u && eb != 0u && rel % eb == 0u) {")
        self.emit("    if (buf_in(vs, bi, bo, 4)) { uint e = rel / eb; uint4 x;")
        self.emit("      if (st == 0u) x = asuint(%s[e]); else if (st == 1u) x = %s[e]; else x = asuint(%s[e]);" % tuple(names))
        self.emit("      r = nd_swz(x, vs.w, st); }")
        self.emit("  } else { uint64_t a = %s;" % a)
        if self.cg_shrink:
            comps = ", ".join(["q.%s" % "xyzw"[4 - nc + k] for k in range(nc)] + ["0u"] * (4 - nc))
            self.emit("    if (buf_in(vs, bi, bo, 4)) { uint4 q = fmt_load_v(vs, a, %du); r = uint4(%s); }" % (nc, comps))
        else:
            self.emit("    if (buf_in(vs, bi, bo, 4)) { %s }" % " ".join("r.%s = fmt_load(vs, a, %d);" % ("xyzw"[k], k) for k in range(nc)))
        self.emit("  }")
        for k in range(nc):
            self.emit("  %s = r.%s;" % (self.vdst(vdata + k), "xyzw"[k]))
        self.emit("}")

    def mubuf(self, ins):
        plan = self.nd_mubuf_plan(ins)
        if plan is None:
            return self.mubuf_body(ins)
        b, kind, what = plan
        start = len(self.lines)
        try:
            self._nd_plain = True
            try:
                self.nd_mubuf_native(ins, b, kind, what)
            except _NdAbort:
                del self.lines[start:]
                self.nd_count("buf", "kept_rewrite")
                self._nd_plain = False
                return self.mubuf_body(ins)
            native = self.lines[start:]
            del self.lines[start:]
            if self.nd_mode == 2:
                self.lines.extend(native)
            else:
                srsrc = ((ins.w[1] >> 16) & 0x1F) * 4
                self.mubuf_body(ins)
                self.nd_wrap(start, native, "nd_ok4(%du, uint4(s[%d], s[%d], s[%d], s[%d]))" % ((b["b"],) + tuple(range(srsrc, srsrc + 4))))
            self.nd_count("buf", "conv")
        except BaseException:
            del self.lines[start:]
            raise
        finally:
            self._nd_plain = False

    def mubuf_body(self, ins):
        n, w = ins.name, ins.w
        if n in ("buffer_gl0_inv", "buffer_gl1_inv"):
            return
        vdata = (w[1] >> 8) & 0xFF
        glc = (w[0] >> 14) & 1
        a, vs, bidx, boff = self.mubuf_addr(w, ins)
        cnt = {"dword": 1, "dwordx2": 2, "dwordx3": 3, "dwordx4": 4, "format_x": 1, "format_xy": 2, "format_xyz": 3,
               "format_xyzw": 4, "ubyte": 1, "sbyte": 1, "ushort": 1, "sshort": 1, "byte": 1, "short": 1}
        p = n.split("_", 2)
        if (self.cg_win or self.cg_typed) and not self._nd_plain and p[0] == "buffer" and p[1] in ("load", "store") and p[2] in cnt:
            if self.mubuf_cg(ins, p[1], p[2], cnt[p[2]], vdata, vs, bidx, boff):
                return
        if p[0] == "buffer" and p[1] in ("load", "store") and p[2] in cnt:
            kind, what = p[1], p[2]
            self.emit("if (act) { uint64_t a = %s; uint4 vs = %s; uint bi = %s, bo = %s; uint o; RWByteAddressBuffer mb = win(a, o);"
                      % (a, vs, bidx, boff))
            size = {"ubyte": 1, "sbyte": 1, "byte": 1, "ushort": 2, "sshort": 2, "short": 2}.get(what, 4)
            if kind == "store" and what.startswith("format"):
                nc = cnt[what]
                vals = [self.vdst(vdata + k) for k in range(nc)] + ["0u"] * (4 - nc)
                self.emit("  if (buf_in(vs, bi, bo, 4)) fmt_store_n(vs, a, uint4(%s), %du);" % (", ".join(vals), nc))
                self.emit("}")
                return
            if self.cg_shrink and kind == "load" and what.startswith("format"):
                nc = cnt[what]
                self.cg_stats["shrink_loads"] += 1
                self.emit("  uint4 r = buf_in(vs, bi, bo, 4) ? fmt_load_v(vs, a, %du) : uint4(0u, 0u, 0u, 0u);" % nc)
                for k in range(nc):
                    self.emit("  %s = r.%s;" % (self.vdst(vdata + k), "xyzw"[4 - nc + k]))
                self.emit("}")
                return
            for k in range(cnt[what]):
                dst = self.vdst(vdata + k)
                chk = "buf_in(vs, bi, bo, %d)" % (size if what.startswith("format") else 4 * k + size)
                if kind == "load":
                    ex = {"ubyte": "mem_ld8(a)", "sbyte": "(uint)((int)(mem_ld8(a) << 24) >> 24)",
                          "ushort": "mem_ld16(a)", "sshort": "(uint)((int)(mem_ld16(a) << 16) >> 16)"}.get(what)
                    if ex is None:
                        ex = ("fmt_load(vs, a, %d)" % k) if what.startswith("format") else ("mb.Load(o + %d)" % (4 * k))
                    self.emit("  %s = %s ? %s : 0u;" % (dst, chk, ex))
                else:
                    if what == "byte": st = "mem_st_bits(a, %s, 8);" % dst
                    elif what == "short": st = "mem_st_bits(a, %s, 16);" % dst
                    elif what.startswith("format"): st = "fmt_store(vs, a, %d, %s);" % (k, dst)
                    else: st = "{ mb.Store(o + %d, %s); mark_dirty(a + %d); }" % (4 * k, dst, 4 * k)
                    self.emit("  if (%s) %s" % (chk, st))
            self.emit("}")
            return
        if n.startswith("buffer_atomic_"):
            op = n[len("buffer_atomic_"):]
            if op.endswith("_x2"): raise Unsupported(n)
            if op not in self.ATOMS: raise Unsupported(n)
            cmp = self.vdst(vdata + 1) if op == "cmpswap" else "0u"
            self.emit("if (act && buf_in(%s, %s, %s, 4)) { uint64_t a = %s; uint r = mem_atomic(a, %d, %s, %s);%s }"
                      % (vs, bidx, boff, a, self.ATOMS[op], self.vdst(vdata), cmp, (" %s = r;" % self.vdst(vdata)) if glc else ""))
            return
        raise Unsupported(n)

    def global_(self, ins):
        n, w = ins.name, ins.w
        off = sx(w[0] & 0xFFF, 12)
        glc = (w[0] >> 16) & 1
        addr, data, saddr, vdst = w[1] & 0xFF, (w[1] >> 8) & 0xFF, (w[1] >> 16) & 0x7F, (w[1] >> 24) & 0xFF
        if saddr != 0x7D:
            self.max_s = max(self.max_s, saddr + 2)
            a = "ptr(s[%d], s[%d]) + v[%d] + (int64_t)(%d)" % (saddr, saddr + 1, addr, off)
            self.max_v = max(self.max_v, addr + 1)
        else:
            a = "ptr(v[%d], v[%d]) + (int64_t)(%d)" % (addr, addr + 1, off)
            self.max_v = max(self.max_v, addr + 2)
        cnt = {"dword": 1, "dwordx2": 2, "dwordx3": 3, "dwordx4": 4, "ubyte": 1, "sbyte": 1, "ushort": 1,
               "sshort": 1, "byte": 1, "short": 1}
        p = n.split("_", 2)
        wk = None
        if self.cg_win and saddr != 0x7D and p[1] in ("load", "store") and p[2] in cnt and p[2].startswith("dword"):
            wk = self.cg_win_site("s[%d]" % saddr, "s[%d]" % (saddr + 1), False)
        if wk is not None:
            self.emit("if (act) { int64_t wd = (int64_t)v[%d] + (int64_t)(%d); uint64_t a = ptr(s[%d], s[%d]) + wd; uint o;"
                      " RWByteAddressBuffer mb = ResourceDescriptorHeap[wc_win(s[%d], wd, %s, a, o)];" % (addr, off, saddr, saddr + 1, saddr, wk))
            for k in range(cnt[p[2]]):
                if p[1] == "load":
                    self.emit("  %s = mb.Load(o + %d);" % (self.vdst(vdst + k), 4 * k))
                else:
                    self.emit("  { mb.Store(o + %d, %s); mark_dirty(a + %d); }" % (4 * k, self.vdst(data + k), 4 * k))
            self.emit("}")
            return
        if p[1] in ("load", "store") and p[2] in cnt:
            self.emit("if (act) { uint64_t a = %s; uint o; RWByteAddressBuffer mb = win(a, o);" % a)
            for k in range(cnt[p[2]]):
                if p[1] == "load":
                    ex = {"ubyte": "mem_ld8(a)", "sbyte": "(uint)((int)(mem_ld8(a) << 24) >> 24)", "ushort": "mem_ld16(a)",
                          "sshort": "(uint)((int)(mem_ld16(a) << 16) >> 16)"}.get(p[2], "mb.Load(o + %d)" % (4 * k))
                    self.emit("  %s = %s;" % (self.vdst(vdst + k), ex))
                else:
                    st = {"byte": "mem_st_bits(a, %s, 8);", "short": "mem_st_bits(a, %s, 16);"}.get(p[2], "{ mb.Store(o + %d, %%s); mark_dirty(a + %d); }" % (4 * k, 4 * k))
                    self.emit("  " + st % self.vdst(data + k))
            self.emit("}")
            return
        if n.startswith("global_atomic_"):
            op = n[len("global_atomic_"):]
            if op not in self.ATOMS: raise Unsupported(n)
            cmp = self.vdst(data + 1) if op == "cmpswap" else "0u"
            self.emit("if (act) { uint r = mem_atomic(%s, %d, %s, %s);%s }"
                      % (a, self.ATOMS[op], self.vdst(data), cmp, (" %s = r;" % self.vdst(vdst)) if glc else ""))
            return
        raise Unsupported(n)

    def ds(self, ins):
        n, w = ins.name, ins.w
        o0, o1 = w[0] & 0xFF, (w[0] >> 8) & 0xFF
        if (w[0] >> 17) & 1: raise Unsupported("GDS")
        addr, d0, d1, vd = w[1] & 0xFF, (w[1] >> 8) & 0xFF, (w[1] >> 16) & 0xFF, (w[1] >> 24) & 0xFF
        off = o0 | (o1 << 8)
        A = "v[%d]" % addr
        self.max_v = max(self.max_v, addr + 1)
        V = self.vdst
        if self.stage == "cs" or n not in ("ds_write_addtid_b32", "ds_read_addtid_b32"):
            self.uses_lds = True
        if n not in ("ds_swizzle_b32", "ds_bpermute_b32", "ds_permute_b32"):
            self.emit("LDS_SYNC();")
        if n == "ds_swizzle_b32":
            if off & 0x8000:
                self.emit("{ uint src = (L & ~3u) | ((0x%x >> ((L & 3) * 2)) & 3); uint val = read_lane(%s, src); if (act) %s = val; }"
                          % (off & 0xFF, V(d0), V(vd)))
            else:
                am, om, xm = off & 0x1F, (off >> 5) & 0x1F, (off >> 10) & 0x1F
                self.emit("{ uint src = (L & ~31u) | ((((L & 31) & 0x%x) | 0x%x) ^ 0x%x); uint val = read_lane(%s, src); if (act) %s = val; }"
                          % (am, om, xm, V(d0), V(vd)))
            return
        if n in ("ds_bpermute_b32",):
            self.emit("{ uint val = read_lane(%s, (%s + %d) >> 2); if (act) %s = val; }" % (V(d0), A, off, V(vd)))
            return
        if n in ("ds_nop",):
            return
        if n in ("ds_write_addtid_b32", "ds_read_addtid_b32"):
            i = "(((m0 & 0xffff) + %d + L * 4) >> 2) & LDS_MASK" % off
            arr = "lds"
            if self.stage != "cs":
                i = "(((m0 & 0xffff) + %d) >> 8) & 15" % off
                arr = "lds_lane"
                self.lane_lds = True
            if n.startswith("ds_write"):
                self.emit("if (act) %s[%s] = %s;" % (arr, i, V(d0)))
            else:
                self.emit("if (act) %s = %s[%s];" % (V(vd), arr, i))
            return
        rd = {"ds_read_b32": 1, "ds_read_b64": 2, "ds_read_b96": 3, "ds_read_b128": 4}
        wr = {"ds_write_b32": 1, "ds_write_b64": 2, "ds_write_b96": 3, "ds_write_b128": 4}
        if n in rd:
            self.emit("if (act) { uint i = (%s + %d) >> 2;" % (A, off))
            for k in range(rd[n]):
                self.emit("  %s = lds[(i + %d) & LDS_MASK];" % (V(vd + k), k))
            self.emit("}")
            return
        if n in wr:
            self.emit("if (act) { uint i = (%s + %d) >> 2;" % (A, off))
            for k in range(wr[n]):
                self.emit("  lds[(i + %d) & LDS_MASK] = %s;" % (k, V(d0 + k)))
            self.emit("}")
            return
        if n in ("ds_read_u8", "ds_read_i8", "ds_read_u16", "ds_read_i16", "ds_read_u8_d16", "ds_read_u16_d16"):
            if n.endswith("d16"): raise Unsupported(n)
            bits = 8 if "8" in n else 16
            ex = "(lds[(b >> 2) & LDS_MASK] >> ((b & 3) * 8)) & 0x%x" % ((1 << bits) - 1)
            if "_i" in n:
                ex = "(uint)((int)((%s) << %d) >> %d)" % (ex, 32 - bits, 32 - bits)
            self.emit("if (act) { uint b = %s + %d; %s = %s; }" % (A, off, V(vd), ex))
            return
        if n in ("ds_write_b8", "ds_write_b16"):
            bits = 8 if n.endswith("8") else 16
            m = (1 << bits) - 1
            self.emit("if (act) { uint b = %s + %d; uint sh = (b & 3) * 8; uint pr;"
                      " InterlockedAnd(lds[(b >> 2) & LDS_MASK], ~(0x%xu << sh), pr);"
                      " InterlockedOr(lds[(b >> 2) & LDS_MASK], (%s & 0x%xu) << sh, pr); }" % (A, off, m, V(d0), m))
            return
        two = {"ds_read2_b32": (1, 4, "r"), "ds_read2_b64": (2, 8, "r"), "ds_read2st64_b32": (1, 256, "r"),
               "ds_read2st64_b64": (2, 512, "r"), "ds_write2_b32": (1, 4, "w"), "ds_write2_b64": (2, 8, "w"),
               "ds_write2st64_b32": (1, 256, "w"), "ds_write2st64_b64": (2, 512, "w")}
        if n in two:
            sz, scale, kind = two[n]
            self.emit("if (act) { uint i0 = (%s + %d) >> 2, i1 = (%s + %d) >> 2;" % (A, o0 * scale, A, o1 * scale))
            for k in range(sz):
                if kind == "r":
                    self.emit("  %s = lds[(i0 + %d) & LDS_MASK]; %s = lds[(i1 + %d) & LDS_MASK];" % (V(vd + k), k, V(vd + sz + k), k))
                else:
                    self.emit("  lds[(i0 + %d) & LDS_MASK] = %s; lds[(i1 + %d) & LDS_MASK] = %s;" % (k, V(d0 + k), k, V(d1 + k)))
            self.emit("}")
            return
        atom = {"add": "InterlockedAdd(lds[i], x, r)", "sub": "InterlockedAdd(lds[i], 0u - x, r)",
                "min_i32": "InterlockedMin(lds[i], (int)x, r)", "max_i32": "InterlockedMax(lds[i], (int)x, r)",
                "min_u32": "InterlockedMin(lds[i], x, r)", "max_u32": "InterlockedMax(lds[i], x, r)",
                "and": "InterlockedAnd(lds[i], x, r)", "or": "InterlockedOr(lds[i], x, r)", "xor": "InterlockedXor(lds[i], x, r)",
                "wrxchg": "InterlockedExchange(lds[i], x, r)", "cmpst": "InterlockedCompareExchange(lds[i], x, y, r)"}
        if n.startswith("ds_"):
            core = n[3:]
            rtn = "_rtn" in core
            core = core.replace("_rtn", "")
            for suf in ("_u32", "_b32"):
                if core.endswith(suf) and not core.startswith(("min", "max")):
                    core = core[: -len(suf)]
            if core in ("min_f32", "max_f32", "inc", "dec", "add_f32"): raise Unsupported(n)
            if core in atom:
                y = V(d1) if core == "cmpst" else "0u"
                self.emit("if (act) { uint i = ((%s + %d) >> 2) & LDS_MASK; uint x = %s, y = %s, r; %s;%s }"
                          % (A, off, V(d0), y, atom[core], (" %s = r;" % V(vd)) if rtn else ""))
                return
        raise Unsupported(n)

    SRV_T = ["Texture1D", "Texture2D", "Texture3D", "Texture2DArray", "Texture1DArray", "Texture2DArray",
             "Texture2DMS", "Texture2DMSArray"]
    UAV_T = ["RWTexture1D", "RWTexture2D", "RWTexture3D", "RWTexture2DArray", "RWTexture1DArray", "RWTexture2DArray",
             None, None]
    NCOORD = [1, 2, 3, 3, 2, 3, 3, 4]
    NGRAD = [2, 4, 6, 4, 2, 4, 0, 0]

    def mimg_addrs(self, ins, count):
        w = ins.w
        nsa = (w[0] >> 1) & 3
        if nsa == 0:
            base = w[1] & 0xFF
            regs = [base + k for k in range(count)]
        else:
            regs = [w[1] & 0xFF]
            for k in range(nsa):
                x = w[2 + k]
                regs += [(x >> (8 * j)) & 0xFF for j in range(4)]
            regs = regs[:count]
            if len(regs) < count: raise Unsupported("NSA address count")
        for r in regs:
            self.max_v = max(self.max_v, r + 1)
        return ["v[%d]" % r for r in regs]

    def probe_site(self):
        self._probe_sites = getattr(self, "_probe_sites", 0) + 1
        return self._probe_sites

    def cg_res(self, srsrc, T, usage):
        if self._nd is not None:
            return "uint2(0u, nd_state(%du))" % self._nd["t"]["b"]
        k = self.pre_sites.get(id(self._cur_ins), {}).get("tex") if self.pre_sites else None
        if k is not None:
            if self.cg_collect is None:
                self.cg_stats["pre_sites"] += 1
            return "pre_res(%du, %s, %s)" % (k, T, usage if isinstance(usage, str) else "%du" % usage)
        if self.cg_tex and isinstance(usage, int) and not self._nd_plain:
            if self.cg_collect is None:
                self.cg_stats["tex_sites"] += 1
            var = "tk_%d_%d" % (srsrc, usage)
            p = self.cg_site("t", "t:%d:%d" % (srsrc, usage), ["s%d" % r for r in range(srsrc, srsrc + 8)],
                             "%s = res_find(%s, %du);" % (var, T, usage), "LkRes %s = (LkRes)0;" % var)
            if p is not None:
                self.cg_stats["tex_gens" if p[1] else "tex_reuses"] += 1
                return "res_use(%s, %s, %du)" % (var, T, usage)
        return "res_lookup(%s, %s)" % (T, usage if isinstance(usage, str) else "%du" % usage)

    def cg_samp(self, ssamp, Sd, cmp):
        if self._nd is not None:
            return "0u"
        if self.cg_tex and not self._nd_plain:
            if self.cg_collect is None:
                self.cg_stats["samp_sites"] += 1
            var = "sk_%d_%d" % (ssamp, cmp)
            p = self.cg_site("s", "s:%d:%d" % (ssamp, cmp), ["s%d" % r for r in range(ssamp, ssamp + 4)],
                             "%s = samp_find(%s, %du);" % (var, Sd, cmp), "LkRes %s = (LkRes)0;" % var)
            if p is not None:
                self.cg_stats["samp_gens" if p[1] else "samp_reuses"] += 1
                return "samp_use(%s, %s, %du)" % (var, Sd, cmp)
        return "samp_lookup(%s, %du)" % (Sd, cmp)

    def mimg_body(self, ins):
        self._cur_ins = ins
        n, w = ins.name, ins.w
        dim = (w[0] >> 3) & 7
        dmask = (w[0] >> 8) & 15
        if (w[0] >> 12) & 1: raise Unsupported("image unnormalized coords")
        if (w[0] >> 15) & 1: raise Unsupported("image r128")
        if (w[0] >> 16) & 3: raise Unsupported("image tfe/lwe")
        if (w[1] >> 30) & 1: raise Unsupported("image a16")
        if (w[1] >> 31) & 1: raise Unsupported("image d16")
        vdata = (w[1] >> 8) & 0xFF
        srsrc, ssamp = ((w[1] >> 16) & 0x1F) * 4, ((w[1] >> 21) & 0x1F) * 4
        self.max_s = max(self.max_s, srsrc + 8, ssamp + 4)
        T = "uint4(s[%d], s[%d], s[%d], s[%d]), uint4(s[%d], s[%d], s[%d], s[%d])" % tuple(range(srsrc, srsrc + 8))
        Sd = "uint4(s[%d], s[%d], s[%d], s[%d])" % tuple(range(ssamp, ssamp + 4))
        comps = [k for k in range(4) if (dmask >> k) & 1]
        nc = self.NCOORD[dim]
        cube = dim == 3
        V = self.vdst

        def outs(expr4):
            for j, k in enumerate(comps):
                self.emit("  %s = %s.%s;" % (V(vdata + j), expr4, "xyzw"[k]))

        if n.startswith("image_sample") or n.startswith("image_gather4") or n == "image_get_lod":
            if dim >= 6: raise Unsupported(n + " msaa")
            mods = n.split("_")[2:] if n.startswith("image_sample") else n.split("_")[2:]
            mods = set(mods)
            if "g16" in mods or "cd" in mods: raise Unsupported(n)
            order = []
            if "o" in mods: order.append(("off", 1))
            if "b" in mods: order.append(("bias", 1))
            if "c" in mods: order.append(("ref", 1))
            if "d" in mods: order.append(("grad", self.NGRAD[dim]))
            order.append(("coord", nc))
            if "l" in mods: order.append(("lod", 1))
            if "cl" in mods: order.append(("clamp", 1))
            total = sum(c for _, c in order)
            regs = self.mimg_addrs(ins, total)
            parts, k = {}, 0
            for nm, c in order:
                parts[nm] = regs[k:k + c]
                k += c
            co = ["asfloat(%s)" % r for r in parts["coord"]]
            if cube:
                co = ["(%s - 1.0f)" % co[0], "(%s - 1.0f)" % co[1], co[2]]
            vec = ("float%d(%s)" % (nc, ", ".join(co))) if nc > 1 else co[0]
            usage = dim | (0x40 if "c" in mods else 0)
            ty = self.SRV_T[dim]
            tx, sx_ = self.cg_res(srsrc, T, dim), self.cg_samp(ssamp, Sd, 1 if "c" in mods else 0)
            self.emit("if (act) { uint2 T = %s; uint S = %s;" % (tx, sx_))
            self.emit("  %s<float4> t = ResourceDescriptorHeap[T.x];" % ty)
            native_off = "o" in mods and n.startswith("image_gather4") and dim in (1, 5)
            if native_off:
                self.emit("  int2 io; { uint o = %s; io = int2((int)(o << 26) >> 26, (int)(o << 18) >> 26); }" % parts["off"][0])
            if "o" in mods and not native_off:
                ncs = 1 if dim in (0, 4) else (3 if dim == 2 else 2)
                offs = ["(float)((int)(o << %d) >> 26) / dm.%s" % (26 - 8 * j, "xyz"[j]) for j in range(ncs)]
                self.emit("  float4 ofs; { uint o = %s; float4 dm = tex_dims(t); ofs = float4(%s%s); }"
                          % (parts["off"][0], ", ".join(offs), ", 0" * (4 - ncs)))
                if nc == 1:
                    vec = "(%s + ofs.x)" % vec
                elif dim in (3, 5):
                    vec = "(%s + float%d(ofs.xy, 0))" % (vec, nc)
                elif dim == 4:
                    vec = "(%s + float2(ofs.x, 0))" % vec
                else:
                    vec = "(%s + ofs.%s)" % (vec, "xyz"[:nc])
            if n == "image_get_lod":
                self.emit("  SamplerState sm = SamplerDescriptorHeap[S];")
                self.emit("  float l = t.CalculateLevelOfDetail(sm, %s); float lu = t.CalculateLevelOfDetailUnclamped(sm, %s);"
                          % (vec if nc <= 3 else vec, vec))
                outs("float4(l, lu, 0, 0)")
                self.emit("}")
                return
            if "c" in mods:
                self.emit("  SamplerComparisonState sm = SamplerDescriptorHeap[S]; float ref = asfloat(%s);" % parts["ref"][0])
            else:
                self.emit("  SamplerState sm = SamplerDescriptorHeap[S];")
            if n.startswith("image_gather4"):
                if "c" in mods:
                    call = "t.GatherCmpRed(sm, %s, ref%s)" % (vec, ", io" if native_off else "")
                else:
                    if len(comps) != 1: raise Unsupported(n + " dmask")
                    call = "t.Gather%s(sm, %s%s)" % (["Red", "Green", "Blue", "Alpha"][comps[0]], vec, ", io" if native_off else "")
                if mods & {"l", "b"}: raise Unsupported(n)
                self.emit("  float4 r = %s;" % call)
                for j in range(4):
                    self.emit("  %s = asuint(r.%s);" % (V(vdata + j), "xyzw"[j]))
                self.emit("}")
                return
            if "c" in mods:
                if "lz" in mods: call = "t.SampleCmpLevelZero(sm, %s, ref)" % vec
                elif "l" in mods or "d" in mods or "b" in mods: raise Unsupported(n)
                else: call = "t.SampleCmp(sm, %s, ref)" % vec
                self.emit("  float4 r = float4(%s, 0, 0, 0);" % call)
            else:
                if "lz" in mods: call = "t.SampleLevel(sm, %s, 0)" % vec
                elif "l" in mods: call = "t.SampleLevel(sm, %s, asfloat(%s))" % (vec, parts["lod"][0])
                elif "b" in mods: call = "t.SampleBias(sm, %s, asfloat(%s))" % (vec, parts["bias"][0])
                elif "d" in mods:
                    g = ["asfloat(%s)" % r for r in parts["grad"]]
                    h = len(g) // 2
                    if cube:
                        dx, dy = "float3(%s, 0)" % ", ".join(g[:h]), "float3(%s, 0)" % ", ".join(g[h:])
                    elif dim == 5:
                        dx, dy = "float2(%s)" % ", ".join(g[:h]), "float2(%s)" % ", ".join(g[h:])
                    else:
                        dx = ("float%d(%s)" % (h, ", ".join(g[:h]))) if h > 1 else g[0]
                        dy = ("float%d(%s)" % (h, ", ".join(g[h:]))) if h > 1 else g[h]
                    if cube: dx, dy = "(%s).xy" % dx, "(%s).xy" % dy
                    call = "t.SampleGrad(sm, %s, %s, %s)" % (vec, dx, dy)
                else:
                    call = "t.Sample(sm, %s)" % vec
                self.emit("  float4 r = %s;" % call)
            self.emit("  probe_rec(%du, T, asuint(r));" % self.probe_site())
            outs("asuint(r)")
            self.emit("}")
            return

        if n in ("image_load", "image_load_mip"):
            regs = self.mimg_addrs(ins, nc + (1 if n == "image_load_mip" else 0))
            mip = regs[nc] if n == "image_load_mip" else "0u"
            ty = self.SRV_T[dim]
            if dim >= 6:
                xy = "int%d(%s)" % (nc - 1, ", ".join(regs[:nc - 1]))
                args = "%s, (int)%s" % (xy, regs[nc - 1])
            else:
                args = "int%d(%s, %s)" % (nc + 1, ", ".join(regs[:nc]), mip)
            self.emit("if (act) { uint2 T = %s; uint4 r;" % self.cg_res(srsrc, T, dim))
            self.emit("  if (T.y == 0) { %s<float4> t = ResourceDescriptorHeap[T.x]; r = asuint(t.Load(%s)); }" % (ty, args))
            self.emit("  else if (T.y == 1) { %s<uint4> t = ResourceDescriptorHeap[T.x]; r = t.Load(%s); }" % (ty, args))
            self.emit("  else { %s<int4> t = ResourceDescriptorHeap[T.x]; r = asuint(t.Load(%s)); }" % (ty, args))
            site = self.probe_site()
            self.emit("  probe_rec(%du, T, r);" % site)
            if nc >= 2:
                self.emit("  probe_at(%du, T, uint2(%s, %s), r);" % (site, regs[0], regs[1]))
            outs("r")
            self.emit("}")
            return

        if n in ("image_store", "image_store_mip") or n.startswith("image_atomic_"):
            ty = self.UAV_T[dim]
            if ty is None: raise Unsupported(n + " msaa")
            regs = self.mimg_addrs(ins, nc + (1 if n == "image_store_mip" else 0))
            idx = ("uint%d(%s)" % (nc, ", ".join(regs[:nc]))) if nc > 1 else regs[0]
            usage = dim | 0x10
            if n == "image_store_mip":
                usage = "%du | ((%s & 0xff) << 8)" % (usage, regs[nc])
            if n.startswith("image_atomic_"):
                op = n[len("image_atomic_"):]
                fn = {"add": "InterlockedAdd", "umax": "InterlockedMax", "umin": "InterlockedMin", "smax": "InterlockedMax",
                      "smin": "InterlockedMin", "and": "InterlockedAnd", "or": "InterlockedOr", "xor": "InterlockedXor",
                      "swap": "InterlockedExchange"}.get(op)
                if fn is None: raise Unsupported(n)
                glc = (w[0] >> 13) & 1
                self.emit("if (act) { uint2 T = %s; uint r = 0;" % self.cg_res(srsrc, T, usage))
                self.emit("  if (T.y == 2) { %s<int> t = ResourceDescriptorHeap[T.x]; int ri; %s(t[%s], (int)%s, ri); r = (uint)ri; }"
                          % (ty, fn, idx, V(vdata)))
                self.emit("  else { %s<uint> t = ResourceDescriptorHeap[T.x]; %s(t[%s], %s, r); }" % (ty, fn, idx, V(vdata)))
                if glc: self.emit("  %s = r;" % V(vdata))
                self.emit("}")
                return
            vals = ["0u"] * 4
            for j, k in enumerate(comps):
                vals[k] = V(vdata + j)
            data = "uint4(%s)" % ", ".join(vals)
            self.emit("if (act) { uint2 T = %s; uint4 d = %s;" % (self.cg_res(srsrc, T, usage), data))
            if nc >= 2:
                self.emit("  probe_at(%du, T, uint2(%s, %s), d);" % (2000 + self.probe_site(), regs[0], regs[1]))
            self.emit("  if (T.y == 0) { %s<float4> t = ResourceDescriptorHeap[T.x]; t[%s] = asfloat(d); }" % (ty, idx))
            self.emit("  else if (T.y == 1) { %s<uint4> t = ResourceDescriptorHeap[T.x]; t[%s] = d; }" % (ty, idx))
            self.emit("  else { %s<int4> t = ResourceDescriptorHeap[T.x]; t[%s] = asint(d); }" % (ty, idx))
            self.emit("}")
            return

        if n == "image_get_resinfo":
            regs = self.mimg_addrs(ins, 1)
            ty = self.SRV_T[dim]
            if dim >= 6: raise Unsupported(n + " msaa")
            self.emit("if (act) { uint2 T = %s; %s<float4> t = ResourceDescriptorHeap[T.x]; uint4 r = 0;" % (self.cg_res(srsrc, T, dim), ty))
            m = regs[0]
            if dim in (0,):
                self.emit("  t.GetDimensions(%s, r.x, r.w);" % m)
            elif dim == 4:
                self.emit("  t.GetDimensions(%s, r.x, r.z, r.w); r.y = r.z;" % m)
            elif dim == 1:
                self.emit("  t.GetDimensions(%s, r.x, r.y, r.w);" % m)
            else:
                self.emit("  t.GetDimensions(%s, r.x, r.y, r.z, r.w);" % m)
                if cube: self.emit("  r.z = r.z / 6;")
            outs("r")
            self.emit("}")
            return
        raise Unsupported(n)

    CG_MAX_KEYS = 16

    def cg_site(self, kind, key, regs, gen_stmt, decl):
        if self.cg_collect is not None:
            self.cg_collect.append((kind, key, tuple(regs)))
            return None
        if self.cg_plan is None:
            return None
        p = self.cg_plan.get((self._cg_ins, kind))
        if p is None or p[0] != key:
            return None
        self.cg_keys[key] = decl
        if p[1]:
            self.emit(gen_stmt)
        return p

    def cg_win_site(self, lo, hi, masked):
        if lo.startswith("s["):
            name = "s%s" % lo[2:-1]
        elif lo in ("vcc.x", "exec.x"):
            name = lo[:-2]
        else:
            return None
        name += "m" if masked else ""
        if self.cg_collect is None:
            self.cg_stats["win_sites"] += 1
        var = "wk_" + name
        base = ("ptr(%s, %s & 0xffff)" if masked else "ptr(%s, %s)") % (lo, hi)
        p = self.cg_site("w", "w:" + name, (cg_regname(lo), cg_regname(hi)), "%s = win_key(%s);" % (var, base),
                         "uint2 %s = uint2(0, 0);" % var)
        if p is None:
            return None
        self.cg_stats["win_sites_cached"] += 1
        self.cg_stats["win_gens" if p[1] else "win_reuses"] += 1
        return var

    def cg_analyze(self, leaders, targets):
        a = Conv(self.code, self.pgm_addr, self.lds_dwords, self.stage, self.regs)
        a.cg_win, a.cg_typed, a.cg_tex, a.cg_dpp = self.cg_win, self.cg_typed, self.cg_tex, self.cg_dpp
        a.nd_mode, a.nd_tex_sites, a.nd_buf_sites, a.nd_tex_lines = self.nd_mode, self.nd_tex_sites, self.nd_buf_sites, self.nd_tex_lines
        insts = a.insts
        sites, kills = [], []
        for ins in insts:
            a._cg_ins = ins.i
            a.cg_collect = []
            start = len(a.lines)
            try:
                a.translate(ins)
            except Unsupported:
                pass
            sites.append(a.cg_collect)
            kills.append(cg_written(a.lines[start:]))
        starts = [k for k, ins in enumerate(insts) if k == 0 or ins.i in leaders]
        bstart = dict((insts[k].i, b) for b, k in enumerate(starts))
        nb = len(starts)
        bend = [(starts[b + 1] if b + 1 < nb else len(insts)) - 1 for b in range(nb)]
        succ = []
        for b in range(nb):
            last = insts[bend[b]]
            s = []
            if last.enc == "SOPP" and last.op in rdna_dis.SOPP_BRANCHES and last.i in targets:
                t = targets[last.i]
                if t in bstart:
                    s.append(bstart[t])
                if last.name != "s_branch" and b + 1 < nb:
                    s.append(b + 1)
            elif b + 1 < nb:
                s.append(b + 1)
            succ.append(s)
        preds = [[] for _ in range(nb)]
        for b in range(nb):
            for s in succ[b]:
                preds[s].append(b)
        count = collections.Counter(key for ss in sites for (_, key, _) in ss)
        keys = sorted(k for k, n in count.items() if n >= 2)
        if not keys:
            return {}
        bit = dict((k, 1 << j) for j, k in enumerate(keys))
        regs_of = {}
        for ss in sites:
            for (_, key, regs) in ss:
                regs_of[key] = regs
        killbits = []
        for kl in kills:
            m = 0
            if kl:
                for key in keys:
                    if any(r in kl for r in regs_of[key]):
                        m |= bit[key]
            killbits.append(m)
        allbits = (1 << len(keys)) - 1

        def transfer(b, avail, rec=None):
            for k in range(starts[b], bend[b] + 1):
                for (kind, key, _) in sites[k]:
                    if key not in bit:
                        continue
                    g = not (avail & bit[key])
                    if rec is not None:
                        rec.append((k, kind, key, g))
                    avail |= bit[key]
                avail &= ~killbits[k]
            return avail
        IN = [0] * nb
        OUT = [allbits] * nb
        changed = True
        while changed:
            changed = False
            for b in range(nb):
                if b == 0 or not preds[b]:
                    inn = 0
                else:
                    inn = allbits
                    for p in preds[b]:
                        inn &= OUT[p]
                IN[b] = inn
                o = transfer(b, inn)
                if o != OUT[b]:
                    OUT[b] = o
                    changed = True
        rec = []
        for b in range(nb):
            transfer(b, IN[b], rec)
        reuse = collections.Counter(key for (_, _, key, g) in rec if not g)
        keep = set()
        for fam in ("w", "t"):
            ks = sorted((k for k in reuse if (k[0] == "w") == (fam == "w")), key=lambda k: (-reuse[k], k))
            keep.update(ks[: self.CG_MAX_KEYS])
        pos_preds = {}
        for b in range(nb):
            pos_preds[starts[b]] = [bend[p] for p in preds[b]] + ([-1] if b == 0 else [])
        gens = set((k, key) for (k, _, key, g) in rec if g)
        for (k0, _, key, g) in rec:
            if g or key not in keep:
                continue
            work = pos_preds.get(k0, [k0 - 1])[:]
            seen = set()
            while work:
                j = work.pop()
                if j < 0:
                    raise AssertionError("cg_analyze: key %s not available at instruction %d" % (key, insts[k0].i))
                if j in seen:
                    continue
                seen.add(j)
                if killbits[j] & bit[key]:
                    raise AssertionError("cg_analyze: key %s killed before instruction %d" % (key, insts[k0].i))
                if (j, key) in gens:
                    continue
                work.extend(pos_preds.get(j, [j - 1]))
        plan = {}
        for (k, kind, key, g) in rec:
            if key in keep:
                plan[(insts[k].i, kind)] = (key, g)
        return plan

    def cg_decls(self):
        return [self.cg_keys[k] for k in sorted(self.cg_keys)]

    def cg_extra_hlsl(self, text):
        out = []
        if "win_key(" in text or "wc_ok(" in text:
            out.append(WINCACHE_HLSL)
        if "fmt_load_n(" in text:
            out.append(TYPEDLOAD_HLSL)
        if "res_use(" in text or "samp_use(" in text:
            out.append(TEXONCE_HLSL)
        if "fmt_load_v(" in text:
            out.append(SHRINK_HLSL)
        if self.nd_decls:
            out.append(ND_HLSL + "".join(self.nd_decls[k] + "\n" for k in sorted(self.nd_decls)))
        return out

    def convert(self, numthreads, rsrc2, wave):
        leaders = {0}
        targets = {}
        for k, ins in enumerate(self.insts):
            if ins.enc == "SOPP" and ins.op in rdna_dis.SOPP_BRANCHES:
                t = ins.i + 1 + sx(ins.w[0] & 0xFFFF, 16)
                targets[ins.i] = t
                leaders.add(t)
                if k + 1 < len(self.insts):
                    leaders.add(self.insts[k + 1].i)
        self.structured = not os.environ.get("DSR_SC_SWITCH") and all(t > i for i, t in targets.items())
        if (self.cg_win or self.cg_tex) and self.cg_plan is None and self.cg_collect is None:
            self.cg_plan = self.cg_analyze(leaders, targets)
        ended = False
        for k, ins in enumerate(self.insts):
            self._cg_ins = ins.i
            if ins.i in leaders:
                if self.structured:
                    if ins.i != 0:
                        if not ended:
                            self.emit("pc = %d;" % ins.i)
                        self.lines.append("    }")
                        self.lines.append("    [branch] if (pc == %d) {" % ins.i)
                    else:
                        self.lines.append("    {")
                else:
                    if ins.i != 0:
                        self.emit("pc = %d; break;" % ins.i)
                    self.lines.append("    case %d:" % ins.i)
                ended = False
                self.emit("act = lane_on(exec);")
            try:
                r = self.translate(ins)
            except Unsupported as ex:
                self.unsupported[str(ex)] += 1
                self.emit("/* UNSUPPORTED %s */" % ins.name)
                continue
            if r == "branch":
                t = targets[ins.i]
                nxt = self.insts[k + 1].i if k + 1 < len(self.insts) else -1
                cond = {"s_branch": "true", "s_cbranch_scc0": "!scc", "s_cbranch_scc1": "scc",
                        "s_cbranch_vccz": "all(vcc == 0)", "s_cbranch_vccnz": "any(vcc != 0)",
                        "s_cbranch_execz": "all(exec == 0)", "s_cbranch_execnz": "any(exec != 0)"}.get(ins.name)
                if cond is None:
                    self.unsupported[ins.name] += 1
                    cond = "false"
                if self.structured:
                    self.emit("pc = (%s) ? %du : %du;" % (cond, t, nxt) if cond != "true" else "pc = %du;" % t)
                    ended = True
                else:
                    self.emit("pc = (%s) ? %d : %d; break;" % (cond, t, nxt))
            elif ins.enc != "SOPP" and ins.name.startswith(("s_and_saveexec", "s_or_saveexec", "s_andn", "s_orn", "s_xor_saveexec",
                                                             "v_cmpx", "s_mov_b64", "s_mov_b32", "s_and_b64", "s_or_b64",
                                                             "s_andn2_b64", "s_xor_b64", "s_cselect_b64", "s_and_b32",
                                                             "s_or_b32", "s_andn2_b32", "s_xor_b32", "s_cselect_b32",
                                                             "s_not_b64", "s_wqm", "s_nand", "s_nor", "s_xnor")):
                self.emit("act = lane_on(exec);")
        nuser = (rsrc2 >> 1) & 0x1F
        init = []
        k = nuser
        for bit, comp in ((7, "x"), (8, "y"), (9, "z")):
            if (rsrc2 >> bit) & 1:
                init.append("s[%d] = gid.%s;" % (k, comp))
                k += 1
        if (rsrc2 >> 10) & 1:
            init.append("s[%d] = %du;" % (k, 0))
            k += 1
        if rsrc2 & 1:
            init.append("s[%d] = 0u;" % k)
            k += 1
        nv = max(self.max_v, 3)
        ns = max(self.max_s, k, 1)
        tidcnt = (rsrc2 >> 11) & 3
        if self.stage != "cs":
            return self.convert_graphics(wave)
        body = chr(10).join(self.lines)
        self.full64 = (wave == 64 and numthreads[0] * numthreads[1] * numthreads[2] == 64 and
                       (self.uses_lds or "read_lane(" in body or "first_active(" in body))
        import re as _re
        lane_table = not self.full64 and _re.search(r"(dpp16|dpp8|read_lane|first_active)\(", body) is not None
        dpp_half = self.cg_dpp and self.full64 and _re.search(r"\b(dpp16|dpp8)\(", body) is not None
        if dpp_half:
            self.cg_stats["dpp_half_calls"] += len(_re.findall(r"\b(dpp16|dpp8)\(", body))
        out = (["static const uint W = %d;" % wave] + (["#define FULL64 1"] if self.full64 else []) + (["#define LANE_TABLE 1"] if lane_table else [])
               + (["#define DPP_HALF 1", "#define LANE_TABLE 1"] if dpp_half else []) + [cg_prelude(PRELUDE, dpp_half)])
        if "fmt_store_n(" in body: out.append(FMT_STORE_N)
        out += self.cg_extra_hlsl(body)
        if self.uses_lds:
            lds = self.lds_dwords or 8192
            size = 1
            while size < lds: size <<= 1
            if size > 8192:
                self.unsupported["LDS > 32 KiB (%d dwords)" % lds] += 1
                size = 8192
            out += ["groupshared uint lds[%d];" % size, "static const uint LDS_MASK = %du;" % (size - 1)]
        out += [r"""uint wqm32(uint x) { uint r = 0; [unroll] for (uint q = 0; q < 8; ++q) if ((x >> (q * 4)) & 15) r |= 15u << (q * 4); return r; }
uint sad8(uint a, uint b) { uint r = 0; [unroll] for (uint k = 0; k < 4; ++k) r += (uint)abs((int)((a >> (k * 8)) & 0xff) - (int)((b >> (k * 8)) & 0xff)); return r; }
uint perm_b32(uint a, uint b, uint c) { uint64_t x = ptr(b, a); uint r = 0;
    [unroll] for (uint k = 0; k < 4; ++k) { uint s = (c >> (k * 8)) & 0xff; uint v;
        if (s < 8) v = (uint)(x >> (s * 8)) & 0xff; else if (s == 12) v = 0; else if (s >= 13) v = 0xff;
        else { uint by = (uint)(x >> (((s - 8) * 2 + 1) * 8)) & 0xff; v = (by & 0x80) ? 0xff : 0; }
        r |= v << (k * 8); } return r; }
float round_ne(float x) { return round(x); }""",
                "[WaveSize(32)]", "[numthreads(%d, %d, %d)]" % numthreads,
                "void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID, uint gi : SV_GroupIndex) {",
                "    L = gi & (W - 1);",
                "    lane_table_init();" if (lane_table or dpp_half) else "",
                "    gid.x += g_limit.w;",
                "    bool launched = all(gid * uint3(%d, %d, %d) + tid < g_limit.xyz);" % numthreads,
                "    uint s[%d]; uint v[%d]; uint2 vcc = 0, exec = ballot(launched); uint m0 = 0xffffffffu; bool scc = false; uint _null = 0;" % (ns, nv),
                "    [unroll] for (uint k = 0; k < %d; ++k) s[k] = k < 16 ? g_ud4[k >> 2][k & 3] : 0u;" % ns,
                "    [unroll] for (uint k2 = 0; k2 < %d; ++k2) v[k2] = 0u;" % nv,
                "    v[0] = tid.x;%s%s" % (" v[1] = tid.y;" if tidcnt >= 1 and nv > 1 else "", " v[2] = tid.z;" if tidcnt >= 2 and nv > 2 else "")]
        init += self.cg_decls()
        out += ["    " + x for x in init]
        out += self.wrap_body(262144)
        text = "\n".join(out)
        if not self.structured and not os.environ.get("DSR_SC_SWITCH"):
            import sc_structure
            try:
                text = sc_structure.restructure_hlsl(text)
            except Exception as ex:
                self.unsupported["restructure failed: %s" % str(ex)[:80]] += 1
        return text

    HELPERS = r"""uint wqm32(uint x) { uint r = 0; [unroll] for (uint q = 0; q < 8; ++q) if ((x >> (q * 4)) & 15) r |= 15u << (q * 4); return r; }
uint sad8(uint a, uint b) { uint r = 0; [unroll] for (uint k = 0; k < 4; ++k) r += (uint)abs((int)((a >> (k * 8)) & 0xff) - (int)((b >> (k * 8)) & 0xff)); return r; }
uint perm_b32(uint a, uint b, uint c) { uint64_t x = ptr(b, a); uint r = 0;
    [unroll] for (uint k = 0; k < 4; ++k) { uint s = (c >> (k * 8)) & 0xff; uint v;
        if (s < 8) v = (uint)(x >> (s * 8)) & 0xff; else if (s == 12) v = 0; else if (s >= 13) v = 0xff;
        else { uint by = (uint)(x >> (((s - 8) * 2 + 1) * 8)) & 0xff; v = (by & 0x80) ? 0xff : 0; }
        r |= v << (k * 8); } return r; }
float round_ne(float x) { return round(x); }"""

    def wrap_body(self, guard):
        if self.structured:
            return ["    uint pc = 0; bool act = true;"] + self.lines + (["    }"] if self.lines else []) + ["}"]
        return (["    uint pc = 0; bool act = true; uint guard = 0;",
                 "    [loop] for (;;) {",
                 "    if (++guard > %du) return;" % guard,
                 "    switch (pc) {"] + self.lines + ["    default: return;", "    }", "    }", "}"])

    def check_lane_lds(self):
        import re as _re
        m0c = None
        wr, rd = set(), set()
        ok = True
        for ln in self.lines:
            t = ln.strip()
            if t.startswith("case ") or t.startswith("default:"):
                m0c = None
            m = _re.match(r"m0 = (0x[0-9a-f]+)u;$", t)
            if m:
                m0c = int(m.group(1), 16)
                continue
            if "lds_lane[" in t:
                m = _re.search(r"lds_lane\[\(\(\(m0 & 0xffff\) \+ (\d+)\) >> 8\) & 15\]", t)
                if not m or m0c is None:
                    ok = False
                    break
                base = (m0c & 0xFFFF) + int(m.group(1))
                if base % 256 or base >= 4096:
                    ok = False
                    break
                (wr if _re.match(r"if \(act\) lds_lane\[", t) else rd).add(base)
            elif _re.search(r"\bm0 = ", t):
                m0c = None
        if not ok or not rd <= wr:
            self.unsupported["LDS addtid in a graphics shader: not provably lane-private"] += 1

    def convert_graphics(self, wave):
        global LAST_NUSER
        if self.uses_lds:
            self.unsupported["LDS in a graphics shader"] += 1
        if getattr(self, "lane_lds", False):
            self.check_lane_lds()
        nv = max(self.max_v, 9)
        r = self.regs
        init = []
        if self.stage == "vs":
            nuser = (r.get(0x08B, 0) >> 1) & 0x1F
            ns = max(self.max_s, 8 + nuser, 4)
            init.append("s[3] = 0x4040u;")
            init.append("[unroll] for (uint u = 0; u < %d; ++u) s[8 + u] = g_ud4[u >> 2][u & 3];" % min(nuser, 16))
            if nuser > 16:
                init.append("{ ByteAddressBuffer udh = ResourceDescriptorHeap[g_samp_table]; [unroll] for (uint u = 16; u < %d; ++u) s[8 + u] = udh.Load(g_samp_mask + (u - 16) * 4); }" % nuser)
            LAST_NUSER = nuser
            init.append("IP_SET_BODY")
            init.append("#ifdef INDEX_PULL")
            init.append("v[5] = ip_index(vid); v[8] = iid;")
            if ns > 10:
                init.append("{ uint fi = ip_first_instance(); if (fi != 0xffffffffu) s[10] = fi; }")
            init.append("#else")
            init.append("v[5] = vid; v[8] = iid;")
            init.append("#endif")
            sig = ["uint vid : SV_VertexID", "uint iid : SV_InstanceID IP_ARG_BODY", "out precise float4 o_pos : SV_Position"]
            sig += ["out float4 o_a%d : ATTR%d" % (a, a) for a in range(16)]
            pre = ["o_pos = float4(0, 0, 0, 1);"] + ["o_a%d = 0;" % a for a in range(16)]
            attr = "[shader(\"vertex\")]"
        else:
            nuser = (r.get(0x00B, 0) >> 1) & 0x1F
            ns = max(self.max_s, nuser + 1, 4)
            init.append("[unroll] for (uint u = 0; u < %d; ++u) s[u] = g_ud4[u >> 2][u & 3];" % min(nuser, 16))
            if nuser > 16:
                init.append("{ ByteAddressBuffer udh = ResourceDescriptorHeap[g_samp_table]; [unroll] for (uint u = 16; u < %d; ++u) s[u] = udh.Load(g_samp_mask + (u - 16) * 4); }" % nuser)
            LAST_NUSER = nuser
            init.append("s[%d] = 0u;" % nuser)
            addr = r.get(0x1B4, r.get(0x1B3, 0x2))
            sizes = [(0, 2, None), (1, 2, None), (2, 2, None), (3, 3, None), (4, 2, None), (5, 2, None), (6, 2, None),
                     (7, 1, None), (8, 1, "asuint(fpos.x)"), (9, 1, "asuint(fpos.y)"), (10, 1, "asuint(fpos.z)"),
                     (11, 1, "asuint(fpos.w)"), (12, 1, "asuint(ff ? 1.0f : -1.0f)"), (13, 1, "0u"), (14, 1, "1u"),
                     (15, 1, "((uint)fpos.x & 0xffff) | ((uint)fpos.y << 16)")]
            need_bary = self.need_bary or bool(self.flat_attrs & self.interp_attrs)
            vg = 0
            for bit, n, val in sizes:
                if (addr >> bit) & 1:
                    if val:
                        init.append("v[%d] = %s;" % (vg, val))
                    elif need_bary and bit in (0, 1, 2, 4, 5, 6):
                        init.append("v[%d] = asuint(g_bary.y); v[%d] = asuint(g_bary.z);" % (vg, vg + 1))
                    vg += n
            for a in sorted(self.interp_attrs):
                if a in self.flat_attrs:
                    init.append("float4 ia_%d = GetAttributeAtVertex(i_a%d, 0) * g_bary.x + GetAttributeAtVertex(i_a%d, 1) * g_bary.y"
                                " + GetAttributeAtVertex(i_a%d, 2) * g_bary.z;" % (a, a, a, a))
                else:
                    init.append("float4 ia_%d = i_a%d;" % (a, a))
            nv = max(nv, vg + 1)
            sig = ["float4 fpos : SV_Position"]
            for a in range(16):
                sig.append("%sfloat4 i_a%d : ATTR%d" % ("nointerpolation " if a in self.flat_attrs else "", a, a))
            sig.append("bool ff : SV_IsFrontFace")
            if need_bary:
                sig.append("float3 g_bary : SV_Barycentrics")
            sig += ["out OT%d o_c%d : SV_Target%d" % (k, k, k) for k in range(8)]
            pre = ["o_c%d = 0;" % k for k in range(8)]
            pre += ["#ifdef VALUE_PROBE",
                    "#if VALUE_PROBE_X == 99999",
                    "{ RWByteAddressBuffer pm = ResourceDescriptorHeap[g_miss]; uint key = ((uint)fpos.x << 16) | (uint)fpos.y; uint prev;",
                    "  pm.InterlockedCompareExchange(VALUE_PROBE_BASE + 4, 0u, key + 1u, prev); g_probe_on = prev == 0u || prev == key + 1u;",
                    "  if (prev == 0u) pm.Store(VALUE_PROBE_BASE + 8, key); }",
                    "#else",
                    "g_probe_on = all(uint2(fpos.xy) == uint2(VALUE_PROBE_X, VALUE_PROBE_Y));",
                    "#endif",
                    "#endif"]
            pre += ["#ifdef STENCIL_STAMP", "o_c7 = OSEL7(float4(STENCIL_STAMP, 0, 0, 1), uint4(STENCIL_STAMP, 0, 0, 1));", "#endif"]
            if self.exports_depth:
                sig.append("out float o_depth : SV_Depth")
                pre.append("o_depth = fpos.z;")
            attr = ""
        prelude = PRELUDE.replace("    uint4 g_limit;", "")
        assert prelude != PRELUDE
        extra = [FMT_STORE_N] if any("fmt_store_n(" in x for x in self.lines) else []
        extra += self.cg_extra_hlsl("\n".join(self.lines))
        if self.stage == "ps": extra = [RT_TYPES] + extra
        if getattr(self, "lane_lds", False):
            extra = ["static uint lds_lane[16];"] + extra
        if self.stage == "vs": extra = [INDEX_PULL] + extra
        entry = "main"
        if self.stage == "vs":
            extra = extra + [VS_ENTRY]
            entry = "VS_ENTRY"
        out = ["static const uint W = %d;" % wave, prelude] + extra + [self.HELPERS] +               (["#ifdef EARLY_DS", "[earlydepthstencil]", "#endif"] if self.stage == "ps" else []) + [
               "void %s(%s) {" % (entry, ", ".join(sig)),
               "    L = WaveGetLaneIndex();"]
        out += ["    " + x for x in pre]
        out += ["    uint s[%d]; uint v[%d]; uint2 vcc = 0, exec = uint2(0xffffffffu, 0xffffffffu); uint m0 = 0xffffffffu; bool scc = false; uint _null = 0;" % (ns, nv),
                "    [unroll] for (uint k = 0; k < %d; ++k) s[k] = 0u;" % ns,
                "    [unroll] for (uint k2 = 0; k2 < %d; ++k2) v[k2] = 0u;" % nv]
        init += self.cg_decls()
        out += ["    " + x for x in init]
        out += self.wrap_body(65536)
        if self.stage == "vs": out.append(VS_IN_WRAPPER)
        return "\n".join(out)


VS_ENTRY = """#ifdef PS_IN_A
#define VS_ENTRY vs_body
#else
#define VS_ENTRY main
#endif"""
VS_IN_WRAPPER = """#ifdef PS_IN_A
float4 ps_in_pick(float4 p[16], uint i) {
    static const uint m4[4] = {PS_IN_A, PS_IN_B, PS_IN_C, PS_IN_D};
    uint m = (m4[i >> 2] >> ((i & 3) * 8)) & 0xffu;
    if (m & 0x20u) { uint d = m >> 6; float c = d >= 2u ? 1.0f : 0.0f; return float4(c, c, c, (d & 1u) ? 1.0f : 0.0f); }
    return p[m & 15u];
}
void main(uint vid : SV_VertexID, uint iid : SV_InstanceID IP_ARG_WRAP, out precise float4 o_pos : SV_Position, %s) {
    IP_SET_WRAP
    float4 p[16];
    vs_body(vid, iid, o_pos, %s);
%s
}
#endif""" % (", ".join("out float4 o_a%d : ATTR%d" % (a, a) for a in range(16)),
             ", ".join("p[%d]" % a for a in range(16)),
             "\n".join("    o_a%d = ps_in_pick(p, %d);" % (a, a) for a in range(16)))


def header_regs(hdr):
    regs = {}
    for k in range(0x60, len(hdr) - 7, 8):
        r, v = struct.unpack_from("<II", hdr, k)
        if r == 0xFFFF:
            break
        regs.setdefault(r, v)
    return regs


def detect_wave(insts):
    names = collections.Counter(i.name for i in insts)
    if any(k.endswith(("saveexec_b64", "wrexec_b64")) for k in names): return 64
    if any(k.endswith(("saveexec_b32", "wrexec_b32")) for k in names): return 32
    for ins in insts:
        if ins.enc in ("SOP1", "SOP2") and ins.name.endswith("_b64") and (((ins.w[0] >> 16) & 0x7F) in (106, 126)):
            return 64
    return 64


def stage_of(regs):
    if 0x20C in regs: return "cs"
    if 0x0C8 in regs or 0x088 in regs: return "vs"
    if 0x008 in regs: return "ps"
    return None


def convert_file(path):
    d = open(path, "rb").read()
    code = struct.unpack("<%dI" % (len(d) // 4), d[: len(d) // 4 * 4])
    hdr_path = path[:-4] + ".hdr"
    regs = header_regs(open(hdr_path, "rb").read()) if os.path.exists(hdr_path) else {}
    stage = stage_of(regs) or "cs"
    nt = tuple(regs.get(r, 1) if 0 < regs.get(r, 1) <= 1024 else 1 for r in (0x207, 0x208, 0x209))
    rsrc2 = regs.get(0x213, 0x84)
    if stage == "cs":
        pgm = (regs.get(0x20C, 0) << 8) | ((regs.get(0x20D, 0) & 0xFF) << 40)
    elif stage == "vs":
        pgm = (regs.get(0x0C8, regs.get(0x088, 0)) << 8) | ((regs.get(0x0C9, regs.get(0x089, 0)) & 0xFF) << 40)
    else:
        pgm = (regs.get(0x008, 0) << 8) | ((regs.get(0x009, 0) & 0xFF) << 40)
    lds = ((rsrc2 >> 15) & 0x1FF) * 128 if stage == "cs" else 0
    c = Conv(code, pgm, lds, stage, regs)
    wave = detect_wave(c.insts)
    global LAST_TEX
    sites = {}
    if stage == "cs":
        LAST_TEX = tex_prov.analyze(c.insts, (rsrc2 >> 1) & 0x1F, sites=sites)
    elif stage == "vs":
        LAST_TEX = tex_prov.analyze(c.insts, min((regs.get(0x08B, 0) >> 1) & 0x1F, 16), 8, sites=sites)
    else:
        LAST_TEX = tex_prov.analyze(c.insts, min((regs.get(0x00B, 0) >> 1) & 0x1F, 16), sites=sites)
    c.pre_sites = sites if (stage == "cs" and c.cg_pre) else {}
    ndm = os.environ.get("DSR_SC_NATIVE_DESC", "")
    c.nd_mode = 0 if ndm in ("", "0") else (2 if ndm == "2" else 1)
    if c.nd_mode and stage != "cs" and not _cg_switch("DSR_SC_NATIVE_DESC_GFX"):
        c.nd_mode = 0
    if c.nd_mode:
        c.nd_tex_sites = dict((ins.i, sites[id(ins)]) for ins in c.insts if id(ins) in sites)
        c.nd_tex_lines = list(LAST_TEX)
        if stage == "cs":
            c.nd_buf_sites = _nd_buf_prov(c.insts, (rsrc2 >> 1) & 0x1F)
        elif stage == "vs":
            c.nd_buf_sites = _nd_buf_prov(c.insts, min((regs.get(0x08B, 0) >> 1) & 0x1F, 16), 8)
        else:
            c.nd_buf_sites = _nd_buf_prov(c.insts, min((regs.get(0x00B, 0) >> 1) & 0x1F, 16))
    global LAST_NUSER
    LAST_NUSER = 0
    r = c.convert(nt, rsrc2, wave), c.unsupported
    if LAST_NUSER > 16:
        r = (r[0].replace("(g_samp_table, g_samp_mask,", "(g_res_table, g_res_mask,"), r[1])
    global LAST_CG
    LAST_CG = dict(c.cg_stats)
    if c.nd_mode:
        LAST_TEX = LAST_TEX + c.nd_info()
    return r


LAST_TEX = []
LAST_CG = {}
LAST_NUSER = 0


def is_compute(hdr_path):
    return 0x20C in header_regs(open(hdr_path, "rb").read())


def shader_stage(path):
    hp = path[:-4] + ".hdr"
    return stage_of(header_regs(open(hp, "rb").read())) if os.path.exists(hp) else None


def compile_hlsl(hp, stage="cs"):
    profile = {"cs": "cs_6_6", "vs": "vs_6_6", "ps": "ps_6_6"}[stage]
    extra = ["-Gis"] if stage == "vs" else []
    r = subprocess.run([DXC, "-T", profile, "-E", "main", "-HV", "2021", "-O3"] + extra + ["-Fo", hp[:-5] + ".dxil", hp],
                       capture_output=True, text=True)
    return r.returncode == 0, r.stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("shader", nargs="?")
    ap.add_argument("-o")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--compile", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--force", action="store_true", help="recompile every shader, even unchanged ones")
    ap.add_argument("--stage", choices=["cs", "vs", "ps"], help="only shaders of this stage")
    a = ap.parse_args()
    if not a.all:
        hlsl, uns = convert_file(a.shader)
        out = a.o or a.shader[:-4] + ".hlsl"
        open(out, "w").write(hlsl)
        print("unsupported:", dict(uns) or "none")
        if any(x.startswith("ndmode=") for x in LAST_TEX):
            open(out[:-5] + ".info", "w").write("images=%d\nstage=%s\n" % (1 if ("T = res_lookup(" in hlsl or "T = res_use(" in hlsl) else 0,
                                                                             shader_stage(a.shader)) + "".join(x + "\n" for x in LAST_TEX))
            print("native descriptors:", dict((k, v) for k, v in LAST_CG.items() if k.startswith("nd_")))
        if a.compile and not uns:
            ok, err = compile_hlsl(out, shader_stage(a.shader) or "cs")
            print("compiled" if ok else err[:3000])
        return
    outdir = os.path.join(OUT, "hlsl")
    os.makedirs(outdir, exist_ok=True)
    files = [f for f in sorted(glob.glob(os.path.join(OUT, "shaders", "*.bin"))) if shader_stage(f)]
    if a.stage:
        files = [f for f in files if shader_stage(f) == a.stage]
    if a.limit: files = files[: a.limit]
    full = compiled = 0
    missing = collections.Counter()
    errors = collections.Counter()
    err_example = {}
    to_compile = []
    for f in files:
        hlsl, uns = convert_file(f)
        name = os.path.basename(f)[:-4]
        hp = os.path.join(outdir, name + ".hlsl")
        old = open(hp).read() if os.path.exists(hp) else None
        if old != hlsl:
            open(hp, "w").write(hlsl)
        open(os.path.join(outdir, name + ".info"), "w").write("images=%d\nstage=%s\n" % (1 if ("T = res_lookup(" in hlsl or "T = res_use(" in hlsl) else 0, shader_stage(f))
                                                              + "".join(x + "\n" for x in LAST_TEX) + ("ud=%d\n" % LAST_NUSER if LAST_NUSER > 16 else ""))
        for k in uns:
            missing[k] += 1
        if uns:
            continue
        full += 1
        if old == hlsl and os.path.exists(hp[:-5] + ".dxil") and not a.force:
            compiled += 1
            continue
        if len(hlsl) > 1000000:
            errors["too large to compile"] += 1
            continue
        to_compile.append((name, hp, shader_stage(f)))
    if a.compile:
        import concurrent.futures
        to_compile.sort(key=lambda x: -os.path.getsize(x[1]))
        sys.stderr.write("  %d shaders up to date, %d to compile\n" % (compiled, len(to_compile)))
        total = len(to_compile)

        def progress(done):
            w = 40
            filled = w * done // max(total, 1)
            sys.stderr.write("\r  compiling [%s%s] %d/%d (%d%%)" % ("#" * filled, "." * (w - filled), done, total,
                                                                    100 * done // max(total, 1)))
            sys.stderr.flush()

        with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
            for i, ((name, hp, stg), (ok, err)) in enumerate(zip(to_compile, ex.map(lambda x: compile_hlsl(x[1], x[2]), to_compile))):
                progress(i + 1)
                if ok:
                    compiled += 1
                else:
                    first = next((l for l in err.splitlines() if "error" in l), err[:200])
                    key = first.split("error:")[-1].strip()[:100]
                    errors[key] += 1
                    err_example.setdefault(key, name)
    if a.compile:
        sys.stderr.write("\n")
    print("%d compute shaders; %d fully converted%s" % (len(files), full, (", %d compiled to DXIL" % compiled) if a.compile else ""))
    print("most common unsupported (shaders affected):")
    for k, v in missing.most_common(30):
        print("  %-40s %5d" % (k, v))
    if errors:
        print("compile errors:")
        for k, v in errors.most_common(10):
            print("  %5d  %s   (e.g. %s)" % (v, k, err_example.get(k, "-")))


if __name__ == "__main__":
    main()
