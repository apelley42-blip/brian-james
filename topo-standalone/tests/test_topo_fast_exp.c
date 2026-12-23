/* Accuracy of the voice envelope exponential against expf, over the range the envelopes use. */
#include <stdio.h>
#include <math.h>
#include "../firmware/src/topo_voices.c"

int main(void) {
    float worst = 0.0f, at = 0.0f;
    for (int i = 0; i <= 200000; i++) {
        float x = -20.0f * (float)i / 200000.0f;
        float ref = expf(x), got = topo_fast_exp(x);
        if (ref < 1e-6f) continue;               /* relative error only where the envelope is audible */
        float rel = fabsf(got - ref) / ref;
        if (rel > worst) { worst = rel; at = x; }
    }
    printf("max relative error %.2e at x=%.3f\n", worst, at);
    if (worst > 2e-3f) { printf("FAIL: too inaccurate\n"); return 1; }
    printf("test_topo_fast_exp: PASS\n");
    return 0;
}
