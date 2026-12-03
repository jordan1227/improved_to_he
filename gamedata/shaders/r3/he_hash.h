#ifndef HE_HASH_H
#define HE_HASH_H
// NLC: integer hash of two floats' bit patterns, 0 <= result < 1. Use it for anything fed with time: the usual
// frac(sin(dot()) * 43758.5453) loses precision as its argument grows, and after a few hours of play many of its
// values are 0 (the watch went dark under weak interference, the PDA glitches shrank to a short loop).
uint he_hash_mix(uint h)
{
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h;
}

float he_hash21(float2 p)
{
    uint2 q = asuint(p);
    return float(he_hash_mix(he_hash_mix(q.x) + q.y) >> 8) * (1.0 / 16777216.0);
}
#endif
