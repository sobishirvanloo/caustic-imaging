#pragma once
#include "entrance.h"
#include "../common/image_utils.h"
#include <algorithm>
#include <iostream>
#include <Eigen/Geometry>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <random>
#include <stdexcept>

namespace optics {
// Binary NSC flux-only source. Only incident rays are stored, never detector
// hits. Global Z is applied to the Source File object, not to its records.
class LaunchFile {
    std::ofstream out;
    std::uint32_t count = 0;
public:
    LaunchFile(const std::string &name, bool enabled) {
        if (!enabled) return;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(name, std::ios::binary);
        std::uint32_t header[52] = {};
        header[0] = 1010;
        header[34] = 4; // mm; format 0, watts 0
        out.write(reinterpret_cast<const char *>(header), sizeof(header));
    }
    void add(double x, double y, const Eigen::Vector3d &air, double power) {
        addAt(x, y, 0.0, air, power);
    }
    void addAt(double x, double y, double z, const Eigen::Vector3d &dir, double power) {
        if (!out.is_open() || power == 0) return;
        float data[7] = {float(x),float(y),float(z),float(dir.x()),float(dir.y()),float(dir.z()),float(power)};
        out.write(reinterpret_cast<const char *>(data), sizeof(data));
        ++count;
    }
    void finish() {
        if (!out.is_open()) return;
        if (!count) throw std::runtime_error("No ray samples in illuminated aperture");
        out.seekp(4);
        out.write(reinterpret_cast<const char *>(&count),sizeof(count));
        out.close();
    }
};

struct Screen {
    double width, height, offsetX, offsetY, focal;
    double index, thickness, distance;
    OpticalMode mode = OpticalMode::Refractive;
    double reflectAngleDeg = 0.0;
    double reflectAzimuthDeg = 0.0;
};

// Single-pass geometric flux through the exported STL height field. Sample
// the projected area of each triangle (not its tilted surface area). Target
// values are used only after binning, not to choose ray directions or power.
inline void predict(const std::string &path, const std::string &prefix, const Screen &s,
                    double width, double height, const Eigen::MatrixXd &target,
                    const Eigen::MatrixXd &source) {
    using Eigen::Vector3d;
    std::ifstream in(path, std::ios::binary);
    in.exceptions(std::ios::failbit | std::ios::badbit);
    in.seekg(80);
    std::uint32_t count;
    in.read(reinterpret_cast<char *>(&count), sizeof(count));
    const int pixels = int(target.rows());
    Eigen::MatrixXd flux = Eigen::MatrixXd::Zero(pixels,pixels);
    const int budget = std::clamp(128*pixels*pixels, 1000000, 8000000);
    const int samples = std::max(4, int(std::ceil(2.*budget/count)));
    const bool reflectiveSourceFile = (s.mode == OpticalMode::Reflective) &&
                                      (source.size() || s.distance > 0.0 || s.reflectAngleDeg > 0.0);
    LaunchFile file(prefix+"_source.DAT",
                    (s.mode == OpticalMode::Refractive && (source.size() || s.distance > 0)) || reflectiveSourceFile);
    const ReflectFrame frame = ReflectFrame::fromAngles(s.reflectAngleDeg, s.reflectAzimuthDeg);
    const Vector3d reflectSrcPos = s.distance * frame.s0;
    const double reflectLaunchDist = std::max({20.0, s.thickness * 4.0, std::max(width, height) * 1.2});
    const Vector3d detCenter = s.focal * frame.d;
    std::mt19937 gen(37411);
    std::uniform_real_distribution<double> uniform(0.,1.);
    double input = 0., tir = 0., loss = 0., uncoated = 0., peak = 0.;
    long long rays = 0;
    const double n = s.index;
    const double airGap = s.distance - s.thickness;
    for (std::uint32_t i=0; i<count; ++i) {
        float data[12];
        in.read(reinterpret_cast<char *>(data), sizeof(data));
        in.ignore(2);
        const Vector3d a = Eigen::Map<Eigen::Vector3f>(data+3).cast<double>();
        const Vector3d b = Eigen::Map<Eigen::Vector3f>(data+6).cast<double>();
        const Vector3d c = Eigen::Map<Eigen::Vector3f>(data+9).cast<double>();
        Vector3d normal = (b-a).cross(c-a);
        if (!normal.allFinite() || normal.squaredNorm()==0) throw std::runtime_error("Degenerate STL");
        if (normal.z() <= 0) continue; // bottom plane or vertical rim
        peak = std::max({peak, a.z(), b.z(), c.z()});
        const double area = normal.z()/2;
        normal.normalize();
        for (int j=0; j<samples; ++j) {
            ++rays;
            // Stratified barycentric quadrature, different phase per facet.
            const double u = std::sqrt((j + uniform(gen))/samples), v = uniform(gen);
            const Vector3d p = (1-u)*a + u*((1-v)*b + v*c);
            double w = area/samples;
            if (source.size()) {
                const int k = int(source.rows());
                const int x = std::clamp(int((0.5+p.x()/width)*k),0,k-1);
                const int y = std::clamp(int((0.5-p.y()/height)*k),0,k-1);
                w *= source(x,y);
            }
            input += w;
            if (s.mode == OpticalMode::Reflective) {
                const Vector3d inc = (s.distance > 0.0)
                    ? (p - reflectSrcPos).normalized()
                    : -frame.s0;
                const double dotIN = inc.dot(normal);
                if (dotIN >= 0.0) { tir += w; continue; }
                const Vector3d origin = (s.distance > 0.0)
                    ? reflectSrcPos
                    : (p - reflectLaunchDist * inc);
                file.addAt(origin.x(), origin.y(), origin.z(), inc, w);
                const Vector3d dir = inc - 2.0 * dotIN * normal;
                const double denom = frame.d.dot(dir);
                if (denom <= 1e-9) { loss += w; continue; }
                const double tHit = frame.d.dot(detCenter - p) / denom;
                if (tHit <= 0.0) { loss += w; continue; }
                const Vector3d rel = (p + tHit * dir) - detCenter;
                const double fx = 0.5 + (rel.dot(frame.u) - s.offsetX) / s.width;
                const double fy = 0.5 - (rel.dot(frame.v) - s.offsetY) / s.height;
                if (!(fx >= 0.0 && fx < 1.0 && fy >= 0.0 && fy < 1.0)) { loss += w; continue; }
                flux(int(fx * pixels), int(fy * pixels)) += w;
                uncoated += w;
                continue;
            }
            Vector3d air(0,0,1), glass(0,0,1);
            double lx = p.x(), ly = p.y();
            if (s.distance > 0) {
                // Specified irradiance on projected exit area. Find the ray
                // through the flat entry plane from the apparent on-axis point.
                const double r = std::hypot(lx,ly);
                const double q = airSlope(r, p.z(), s.thickness, s.distance, n);
                if (r > 0) {
                    air = Vector3d(lx*q/r, ly*q/r, 1).normalized();
                    glass.head<2>() = air.head<2>()/n;
                    glass.z() = std::sqrt(1-glass.head<2>().squaredNorm());
                    lx *= q*airGap/(2*r);
                    ly *= q*airGap/(2*r);
                }
            }
            file.add(lx,ly,air,w);
            const double ci = normal.dot(glass);
            const double k = 1-n*n*(1-ci*ci);
            if (ci <= 0) throw std::runtime_error("Exit facet occluded from the source");
            if (k <= 0) { tir += w; continue; }
            const double ct = std::sqrt(k);
            const Vector3d dir = n*glass + (ct-n*ci)*normal;
            if (dir.z() <= 0) { loss += w; continue; }
            const Vector3d hit = p + ((s.focal-p.z())/dir.z())*dir;
            const double fx = .5 + (hit.x()-s.offsetX)/s.width;
            const double fy = .5 - (hit.y()-s.offsetY)/s.height;
            if (!(fx>=0 && fx<1 && fy>=0 && fy<1)) { loss += w; continue; }
            flux(int(fx*pixels),int(fy*pixels)) += w;
            auto pass = [](double ni, double no, double a, double b) {
                const double rs = (ni*a-no*b)/(ni*a+no*b);
                const double rp = (no*a-ni*b)/(no*a+ni*b);
                return 1.-.5*(rs*rs+rp*rp);
            };
            uncoated += w*pass(1,n,air.z(),glass.z())*pass(n,1,ci,ct);
        }
    }
    file.finish();
    const double received = flux.sum();
    if (!(input > 0 && received > 0 && peak < s.focal)) throw std::runtime_error("Invalid detector geometry or zero received power");
    const Eigen::MatrixXd image = flux / received;
    const Eigen::MatrixXd reference = target / target.sum();
    const double tv = (image-reference).cwiseAbs().sum()/2.;
    const Eigen::MatrixXd centered = image.array()-image.mean();
    const Eigen::MatrixXd refCentered = reference.array()-reference.mean();
    const double denom = centered.norm()*refCentered.norm();
    const double corr = denom > 1e-18 ? (centered.array()*refCentered.array()).sum()/denom : 0.;
    const double scale = reference.maxCoeff();
    save_image((prefix+".png").c_str(), image/scale);
    save_image((prefix+"_error.png").c_str(), (image-reference).cwiseAbs()/scale);
    std::ofstream raw(prefix+".csv");
    raw.exceptions(std::ios::failbit | std::ios::badbit);
    raw << std::setprecision(14);
    for (int y=0; y<pixels; ++y) {
        for (int x=0; x<pixels; ++x) raw << (x ? "," : "") << flux(x,y)/input;
        raw << '\n';
    }
    raw.close();
    std::ofstream info(prefix+".json");
    info.exceptions(std::ios::failbit | std::ios::badbit);
    info << std::setprecision(12) << "{\n  \"model\": \"STL direct geometric prediction, not OpticStudio\","
         << "\n  \"pixels\": " << pixels << ",\n  \"samples\": " << rays
         << ",\n  \"maxSagMm\": " << peak << ",\n  \"captured\": " << received/input
         << ",\n  \"tir\": " << tir/input << ",\n  \"missed\": " << loss/input
         << ",\n  \"estimatedUncoatedTransmission\": " << uncoated/input
         << ",\n  \"totalVariation\": " << tv << ",\n  \"correlation\": ";
    if (denom > 1e-18) info << corr; else info << "null";
    info << "\n}\n";
    info.close();
    std::cout << "DETECTOR: STL prediction " << pixels << "x" << pixels << ", samples=" << rays
              << ", captured=" << received/input << ", TIR=" << tir/input << ", flux TV=" << tv << '\n';
    if (tv > .1 || tir/input > .001 || received/input < .95)
        std::cerr << "Warning: large detector error or loss. Inspect detector_error.png and increase mesh resolution or projection distance.\n";
}
} // namespace optics
