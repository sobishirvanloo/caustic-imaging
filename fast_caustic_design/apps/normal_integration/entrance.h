#pragma once
#include <Eigen/Core>
#include <cmath>

namespace optics {
enum class OpticalMode {
    Refractive,
    Reflective
};

// Orthonormal frame for a tilted reflective caustic mirror centered at (0,0,0)
// with outward curved surface along +Z.
//   angleDeg   : polar reflection angle theta from +Z (0..75 deg)
//   azimuthDeg : azimuth phi around +Z (0 = +X, 90 = +Y, 180 = -X, 270 = -Y)
// Matches OpticStudio NSC Euler tilts (Order 0: Rx, then Ry, then Rz):
//   Detector: TiltX = 0,   TiltY =  theta, TiltZ = phi
//   Source  : TiltX = 180, TiltY = -theta, TiltZ = phi
struct ReflectFrame {
    Eigen::Vector3d d;   // Mirror -> detector unit axis
    Eigen::Vector3d u;   // Detector +X unit axis
    Eigen::Vector3d v;   // Detector +Y unit axis
    Eigen::Vector3d s0;  // Mirror -> source unit axis (incoming propagation = -s0)

    static ReflectFrame fromAngles(double angleDeg, double azimuthDeg) {
        constexpr double kPi = 3.14159265358979323846;
        const double th = angleDeg * kPi / 180.0;
        const double ph = azimuthDeg * kPi / 180.0;
        const double ct = std::cos(th), st = std::sin(th);
        const double cp = std::cos(ph), sp = std::sin(ph);
        // Start with the standard rotated frame (u0, v0, d), then untwist (u0, v0)
        // by -phi around d so (u, v) stays aligned with the mirror's (X, Y) axes
        // at EVERY azimuth 0..360 deg (zero curl -> exact integrable mirror surface!).
        const Eigen::Vector3d d(st * cp, st * sp, ct);
        const Eigen::Vector3d u0(ct * cp, ct * sp, -st);
        const Eigen::Vector3d v0(-sp, cp, 0.0);
        ReflectFrame f;
        f.d  = d;
        f.u  = cp * u0 - sp * v0;
        f.v  = sp * u0 + cp * v0;
        f.s0 = Eigen::Vector3d(-st * cp, -st * sp, ct);
        return f;
    }
};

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
