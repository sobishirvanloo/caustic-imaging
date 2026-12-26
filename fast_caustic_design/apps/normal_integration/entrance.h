#pragma once
#include <cmath>

namespace optics {
// For a point at (0,0,-distance), solve for the launch slope in air that
// reaches radius rho at the exit after refraction through z=-thickness.
// The two segments have radii air*tan(theta) and glass*tan(theta_g),
// where sin(theta_g)=sin(theta)/index. Distance zero means parallel light.
inline double airSlope(double rho, double sag, double thickness, double distance, double index) {
    if (distance == 0 || rho == 0) return 0;
    const double air = distance - thickness;
    const double glass = sag + thickness;
    double lo = 0, hi = rho / air;
    const double n2 = index * index;
    for (int step = 0; step < 42; ++step) {
        const double q = 0.5 * (lo + hi);
        const double reach = air * q + glass * q / std::sqrt(n2 + (n2-1) * q*q);
        if (reach < rho) lo = q;
        else hi = q;
    }
    return 0.5 * (lo + hi);
}
} // namespace optics
