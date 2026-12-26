#pragma once
#include "entrance.h"
#include "mesh.h"
#include <Eigen/Sparse>
#include <array>
#include <stdexcept>

namespace optics {
// Least-squares projection of the Snell gradient onto a continuous linear
// height field. Fit the actual facets (including rim facets), not a smoothed
// vertex normal. Fix XY and remove one height degree of freedom. The stiffness
// matrix depends only on XY and can be reused throughout the fixed-point loop.
class FacetFit {
    struct Face {
        Eigen::Vector2d center;
        std::array<Eigen::Vector2d, 3> grad;
        double area;
    };
    std::vector<Face> faces;
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> system;
    Eigen::Vector2d half;
public:
    explicit FacetFit(const Mesh &mesh) : half(mesh.width / 2, mesh.height / 2) {
        std::vector<Eigen::Triplet<double>> terms;
        terms.reserve(9 * mesh.triangles.size());
        faces.reserve(mesh.triangles.size());
        for (const auto &tri : mesh.triangles) {
            // Existing OBJ/STL convention: invert both internal XY axes.
            Eigen::Vector2d p[3];
            for (int k = 0; k < 3; ++k)
                p[k] = half - Eigen::Map<const Eigen::Vector2d>(mesh.source_points[tri[k]].data());
            const Eigen::Vector2d a = p[1]-p[0], b = p[2]-p[0];
            const double det = a.x()*b.y() - a.y()*b.x();
            if (!(det > 0)) throw std::runtime_error("Degenerate lens triangle");
            Face face;
            face.center = (p[0]+p[1]+p[2])/3.;
            face.area = det/2.;
            for (int k = 0; k < 3; ++k) {
                Eigen::Vector2d e = p[(k+2)%3] - p[(k+1)%3];
                face.grad[k] = Eigen::Vector2d(-e.y(), e.x()) / det;
            }
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    if (tri[i] && tri[j])
                        terms.emplace_back(tri[i]-1, tri[j]-1, face.area * face.grad[i].dot(face.grad[j]));
            faces.push_back(face);
        }
        const int count = int(mesh.source_points.size()) - 1;
        Eigen::SparseMatrix<double> matrix(count, count);
        matrix.setFromTriplets(terms.begin(), terms.end());
        system.compute(matrix);
        if (system.info() != Eigen::Success) throw std::runtime_error("Surface factorization failed");
    }

    void solve(Mesh &mesh, const std::vector<Eigen::Vector2d> &goals, double focal,
               double thickness, double distance, double n, int iterations,
               OpticalMode mode = OpticalMode::Refractive,
               double reflectAngleDeg = 0.0, double reflectAzimuthDeg = 0.0) const {
        const ReflectFrame frame = ReflectFrame::fromAngles(reflectAngleDeg, reflectAzimuthDeg);
        const Eigen::Vector3d srcPos = distance * frame.s0;
        Eigen::VectorXd sag = Eigen::VectorXd::Zero(mesh.source_points.size());
        for (int pass = 0; pass < iterations; ++pass) {
            Eigen::VectorXd rhs = Eigen::VectorXd::Zero(sag.size()-1);
            for (size_t i = 0; i < faces.size(); ++i) {
                const auto &tri = mesh.triangles[i];
                const auto &face = faces[i];
                const double z = (sag[tri[0]] + sag[tri[1]] + sag[tri[2]]) / 3.;
                const auto &p = face.center;
                Eigen::Vector3d normal;
                if (mode == OpticalMode::Reflective) {
                    const Eigen::Vector3d pos(p.x(), p.y(), z);
                    const Eigen::Vector3d s = (distance > 0.0)
                        ? (srcPos - pos).normalized()
                        : frame.s0;
                    // Target point on the detector plane centered at f*d with basis (u, v).
                    // goals[i] already contains (targetOffset + centered target coord).
                    const Eigen::Vector3d target = focal * frame.d + goals[i].x() * frame.u + goals[i].y() * frame.v;
                    const Eigen::Vector3d t = (target - pos).normalized();
                    normal = s + t;
                    if (!(normal.z() > 0 && normal.dot(t) > 0 && normal.dot(s) > 0))
                        throw std::runtime_error("Unreachable reflection angle; increase screen distance or adjust reflection angle");
                } else {
                    const double rho = p.norm();
                    const double q = airSlope(rho, z, thickness, distance, n);
                    // a = n * incident unit direction INSIDE the glass. Tangential
                    // optical momentum is conserved at the plane entrance.
                    Eigen::Vector3d a(0,0,n);
                    if (rho > 0 && q > 0) {
                        a.head<2>() = p * (q / (rho * std::hypot(1.,q)));
                        a.z() = std::sqrt(n*n - a.head<2>().squaredNorm());
                    }
                    Eigen::Vector3d t(goals[i].x()-p.x(), goals[i].y()-p.y(), focal-z);
                    t.normalize();
                    normal = a - t;
                    if (!(normal.z() > 0 && normal.dot(t) > 0))
                        throw std::runtime_error("Unreachable refraction angle; increase the screen/source distance or reduce the offset");
                }
                const Eigen::Vector2d slope = -normal.head<2>() / normal.z();
                for (int k = 0; k < 3; ++k)
                    if (tri[k]) rhs[tri[k]-1] += face.area * face.grad[k].dot(slope);
            }
            Eigen::VectorXd next(sag.size());
            next[0] = 0;
            next.tail(rhs.size()) = system.solve(rhs);
            if (system.info() != Eigen::Success || !next.allFinite())
                throw std::runtime_error("Surface solve failed");
            next.array() -= next.minCoeff();
            if (!(next.maxCoeff() < focal)) throw std::runtime_error("Detector intersects lens; increase focal distance");
            const double change = (next-sag).cwiseAbs().maxCoeff();
            sag.swap(next);
            if (change < 1e-10) break;
        }
        for (size_t i = 0; i < mesh.source_points.size(); ++i)
            mesh.source_points[i][2] = -sag[i]; // exporter reverses Z as well
    }
};
} // namespace optics
