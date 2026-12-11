#include <math.h>
/* detector: u=|x|^p, instant attack, one-pole release (a); then static curve; then GR release smoothing (a2) */
void gr_track(const double *x, double *out, long n, double p, double a, double a2,
              double T, double W, double R) {
    double e = 0.0, s = 0.0;
    for (long i = 0; i < n; i++) {
        double u = pow(fabs(x[i]), p);
        e = u > e ? u : a * e + (1 - a) * u;
        double L = 20.0 / p * log10(e > 1e-12 ? e : 1e-12);
        double g;
        if (L > T + W / 2) g = 0.0;
        else if (L < T - W / 2) g = L - T;
        else { double q = T + W / 2 - L; g = -q * q / (2 * W); }
        if (g < -R) g = -R;
        s = g > s ? g : a2 * s + (1 - a2) * g;
        out[i] = s;
    }
}
