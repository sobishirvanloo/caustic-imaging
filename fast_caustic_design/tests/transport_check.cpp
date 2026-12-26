#include "transport_map.h"
#include "utils/mesh_utils.h"
#include <iostream>

int main() {
    using namespace otmap;
    using surface_mesh::Surface_mesh;
    auto mesh = std::make_shared<Surface_mesh>();
    generate_quad_mesh(5, 5, *mesh);
    auto density = std::make_shared<Eigen::VectorXd>(16);
    TransportMap map(mesh, mesh, density);
    map.init_inverse();
    map.init_forward();
    for (int sign : {-1, 1}) {
        for (int i = 0; i < 16; ++i) (*density)[i] = 20 + sign * i;
        for (Eigen::Vector2d p : {Eigen::Vector2d(.25, .40), Eigen::Vector2d(.75, .5)}) {
            if (!map.inv(p).isApprox(p, 1e-10) || !map.fwd(p).isApprox(p, 1e-10)) {
                std::cerr << "Identity map moved point on a cell boundary: " << p.transpose() << '\n';
                return 1;
            }
        }
    }
}
