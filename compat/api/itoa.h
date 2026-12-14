#pragma once
// MeshCore's decimal formatting helper expects the Arduino ltoa extension.
static inline char *ltoa(long value, char *out, int radix) {
    if (radix == 10)
        sprintf(out, "%ld", value);
    else
        out[0] = 0;
    return out;
}
