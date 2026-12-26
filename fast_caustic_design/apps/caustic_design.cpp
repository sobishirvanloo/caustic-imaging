/*
 * Copyright (C) 2025 Dylan Missuwe
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <iostream>
#include "common/otsolver_options.h"
#include "utils/eigen_addons.h"
#include "common/image_utils.h"
#include "common/generic_tasks.h"
#include "utils/BenchTimer.h"
#include <surface_mesh/Surface_mesh.h>
#include "utils/rasterizer.h"


#include "normal_integration/facet_fit.h"
#include "normal_integration/detector.h"
#include <stdexcept>
#include <clocale>
#include "normal_integration/mesh.h"

using namespace Eigen;
using namespace surface_mesh;
using namespace otmap;

void output_usage()
{
  std::cout << "\033[1;36m" << "CAUSTIC DESIGN - 3D Caustic Surface Generator" << "\033[0m" << std::endl;
  std::cout << "Generates 3D lens surfaces that create desired light patterns (caustics)" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "USAGE:" << "\033[0m" << std::endl;
  std::cout << "  caustic_design -in_trg <target_image> [options]" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "REQUIRED PARAMETERS:" << "\033[0m" << std::endl;
  std::cout << "  -in_trg <filename>     Target caustic pattern image (what you want the light to look like)" << std::endl;
  std::cout << "                         Supported formats: PNG, BMP, JPG, and other CImg formats" << std::endl;
  std::cout << "                         Must be square (same width and height)" << std::endl;
  std::cout << "                         OR use procedural patterns: :id:resolution: (e.g., :8:256:)" << std::endl;
  std::cout << "                         Available patterns: 1=constant, 5=linear, 6=circles+boundary," << std::endl;
  std::cout << "                         8=circles, 10=single black dot, 11=single white dot," << std::endl;
  std::cout << "                         21-25=research examples, 31-33=advanced patterns, etc." << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "LENS GEOMETRY OPTIONS:" << "\033[0m" << std::endl;
  std::cout << "  -res <value>           Mesh resolution for the caustic surface (default: 100)" << std::endl;
  std::cout << "                         Higher values = more detail but slower computation" << std::endl;
  std::cout << "  -focal_l <value>       Focal length of the caustic lens (default: 1.0)" << std::endl;
  std::cout << "                         Distance from lens to projection plane" << std::endl;
  std::cout << "  -thickness <value>     Physical thickness of the lens (default: 0.2)" << std::endl;
  std::cout << "                         Controls how thick the final 3D model will be" << std::endl;
  std::cout << "  -mesh_width <value>    Physical width of the lens (default: 1.0)" << std::endl;
  std::cout << "                         For circle shape, this is the diameter (or X axis)" << std::endl;
  std::cout << "  -mesh_height <value>   Physical height of the lens (default: same as -mesh_width)" << std::endl;
  std::cout << "                         For circle shape, this is the Y axis (ellipse if != width)" << std::endl;
  std::cout << "  -shape <rect|circle>   Lens frame shape: 'rect' or 'circle' (default: 'rect')" << std::endl;
  std::cout << "  -ior <value>           Refractive index n of the lens material (default: 1.55)" << std::endl;
  std::cout << "  -mode <type>           Optical mode: 'refractive' (lens) or 'reflective' (mirror)" << std::endl;
  std::cout << "  -reflect_angle <deg>   Polar reflection angle from +Z for mirror mode (0-75, default: 30)" << std::endl;
  std::cout << "  -reflect_azimuth <deg> Azimuth angle around +Z for mirror mode (default: 0 = +X)" << std::endl;
  std::cout << "  -material <name>       Optical material / Zemax catalog name (metadata)" << std::endl;
  std::cout << "  -wavelength <nm>       Design wavelength in nanometers (metadata)" << std::endl;
  std::cout << "  -src_dist <value>      Apparent source distance from z=0 (> thickness; 0 = collimated)" << std::endl;
  std::cout << "  -trg_width <value>     Projected target pattern width (default: same as -mesh_width)" << std::endl;
  std::cout << "  -trg_height <value>    Projected target pattern height (default: same as -mesh_height)" << std::endl;
  std::cout << "  -trg_off_x <value>     Target pattern X offset on screen (default: 0.0)" << std::endl;
  std::cout << "  -trg_off_y <value>     Target pattern Y offset on screen (default: 0.0)" << std::endl;
  std::cout << "  -outer_itr <value>     Outer normal-integration iterations (default: 10)" << std::endl;
  std::cout << "  -center_xy             Center OBJ X/Y on (0,0) optical axis (recommended for Zemax)" << std::endl;
  std::cout << "  -stl_output <path>     Also export watertight binary STL (for Zemax Non-Sequential CAD)" << std::endl;
  std::cout << "  -detector <prefix>     Predict flux from STL; write PNG, CSV, JSON, error map and optional source rays" << std::endl;
  std::cout << "  -zemax_dat <path>      Also export Zemax Grid Sag .DAT (units: mm, Sequential Mode)" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "SOURCE LIGHT OPTIONS:" << "\033[0m" << std::endl;
  std::cout << "  -in_src <filename>     Source light distribution image (optional)" << std::endl;
  std::cout << "                         If not provided, uniform light distribution is used" << std::endl;
  std::cout << "                         Same format requirements as target image" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "OUTPUT OPTIONS:" << "\033[0m" << std::endl;
  std::cout << "  -output <path>         Output file path (default: './output.obj')" << std::endl;
  std::cout << "                         Can specify full path with filename or just directory" << std::endl;
  std::cout << "                         If directory only, 'output.obj' will be used as filename" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "SOLVER OPTIONS:" << "\033[0m" << std::endl;
  std::cout << "  -beta <method>         Optimization method: 'cj' (conjugate jacobian) or '0' (zero)" << std::endl;
  std::cout << "                         Default: 'cj' (recommended for better performance)" << std::endl;
  std::cout << "  -itr <max_iterations>  Maximum solver iterations (default: 1000)" << std::endl;
  std::cout << "  -th <threshold>        Convergence threshold (default: 1e-7)" << std::endl;
  std::cout << "                         Lower values = more precise but slower" << std::endl;
  std::cout << "  -ratio <max_ratio>     Maximum target ratio (default: unlimited)" << std::endl;
  std::cout << "  -v <level>             Verbosity level 0-10 (default: 1)" << std::endl;
  std::cout << "                         0=silent, 1=normal, 10=very detailed" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;33m" << "HELP:" << "\033[0m" << std::endl;
  std::cout << "  -h, -help              Show this help message" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;32m" << "EXAMPLES:" << "\033[0m" << std::endl;
  std::cout << "  Basic usage:" << std::endl;
  std::cout << "    caustic_design -in_trg my_pattern.png" << std::endl;
  std::cout << std::endl;
  std::cout << "  High resolution with custom focal length:" << std::endl;
  std::cout << "    caustic_design -in_trg pattern.png -res 200 -focal_l 2.0" << std::endl;
  std::cout << std::endl;
  std::cout << "  With custom source light and output directory:" << std::endl;
  std::cout << "    caustic_design -in_trg target.png -in_src source.png -output ./results/" << std::endl;
  std::cout << std::endl;
  std::cout << "  Using procedural pattern (circles):" << std::endl;
  std::cout << "    caustic_design -in_trg :8:256: -res 150" << std::endl;
  std::cout << std::endl;
  std::cout << "  Testing with single black dot pattern:" << std::endl;
  std::cout << "    caustic_design -in_trg :10:128: -focal_l 1.5" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;34m" << "OUTPUT:" << "\033[0m" << std::endl;
  std::cout << "  The program generates a 3D model file (.obj format) that can be:" << std::endl;
  std::cout << "  * 3D printed to create a physical caustic lens" << std::endl;
  std::cout << "  * Imported into 3D modeling software (Blender, Maya, etc.)" << std::endl;
  std::cout << "  * Used in optical simulations" << std::endl;
  std::cout << std::endl;

  std::cout << "\033[1;35m" << "NOTES:" << "\033[0m" << std::endl;
  std::cout << "  * Images must be square (same width and height)" << std::endl;
  std::cout << "  * Higher resolution (-res) gives more detail but takes longer" << std::endl;
  std::cout << "  * Default refractive index is 1.55 (typical plastic/glass)" << std::endl;
  std::cout << "  * The detector is at +f from minimum exit sag; light travels along +Z" << std::endl;
  std::cout << "  * Procedural patterns are useful for testing - try :8:256: for circles" << std::endl;
  std::cout << "  * Output path can be full filename or directory (defaults to 'output.obj')" << std::endl;
  std::cout << std::endl;
}

struct CLIopts : CLI_OTSolverOptions
{
  std::string filename_src;
  bool uniform_src;

  std::string filename_trg;

  std::string output_path;

  bool inv_mode;

  int resolution;

  double focal_l;
  double thickness;
  double mesh_width;
  double mesh_height;
  double ior;
  std::string material;
  double wavelength_nm;
  double src_dist;
  double trg_width;
  double trg_height;
  double trg_off_x;
  double trg_off_y;
  int outer_itr;
  bool center_xy;
  std::string stl_output, detector;
  std::string zemax_dat;
  LensShape shape;
  optics::OpticalMode mode;
  double reflect_angle_deg;
  double reflect_azimuth_deg;

  void set_default()
  {
    filename_src = "";
    uniform_src = false;
    filename_trg = "";

    output_path = "./output.obj";
    stl_output = "";
    zemax_dat = "";

    resolution = 100;

    focal_l = 1.0;
    thickness = 0.2;
    mesh_width = 1.0;
    mesh_height = 1.0;
    ior = 1.55;
    material = "";
    wavelength_nm = 587.6;
    src_dist = 0.0;
    trg_width = -1.0;
    trg_height = -1.0;
    trg_off_x = 0.0;
    trg_off_y = 0.0;
    outer_itr = 10;
    center_xy = false;
    shape = LensShape::Rect;
    mode = optics::OpticalMode::Refractive;
    reflect_angle_deg = 30.0;
    reflect_azimuth_deg = 0.0;

    CLI_OTSolverOptions::set_default();
  }

  bool load(const InputParser &args)
  {
    set_default();

    CLI_OTSolverOptions::load(args);

    std::vector<std::string> value;

    if(args.getCmdOption("-in_src", value))
      filename_src = value[0];
    else
      uniform_src = true;

    if(args.getCmdOption("-in_trg", value))
      filename_trg = value[0];
    else
      return false;

    if(args.getCmdOption("-output", value))
      output_path = value[0];

    if(args.getCmdOption("-stl_output", value))
      stl_output = value[0];

    if(args.getCmdOption("-detector", value)) {
      detector = value[0];
      if (stl_output.empty()) throw std::invalid_argument("-detector requires -stl_output");
    }
    if(args.getCmdOption("-zemax_dat", value))
      zemax_dat = value[0];

    if(args.getCmdOption("-res", value))
      resolution = std::atoi(value[0].c_str());

    if(args.getCmdOption("-focal_l", value))
      focal_l = std::atof(value[0].c_str());

    if(args.getCmdOption("-thickness", value))
      thickness = std::atof(value[0].c_str());

    if(args.getCmdOption("-mesh_width", value)) {
      mesh_width = std::atof(value[0].c_str());
      mesh_height = mesh_width;
    }

    if(args.getCmdOption("-mesh_height", value))
      mesh_height = std::atof(value[0].c_str());

    if(args.getCmdOption("-ior", value))
      ior = std::atof(value[0].c_str());

    if(args.getCmdOption("-material", value))
      material = value[0];

    if(args.getCmdOption("-wavelength", value))
      wavelength_nm = std::atof(value[0].c_str());

    if(args.getCmdOption("-src_dist", value))
      src_dist = std::atof(value[0].c_str());

    if(args.getCmdOption("-trg_width", value))
      trg_width = std::atof(value[0].c_str());

    if(args.getCmdOption("-trg_height", value))
      trg_height = std::atof(value[0].c_str());

    if(args.getCmdOption("-trg_off_x", value))
      trg_off_x = std::atof(value[0].c_str());

    if(args.getCmdOption("-trg_off_y", value))
      trg_off_y = std::atof(value[0].c_str());

    if(args.getCmdOption("-outer_itr", value))
      outer_itr = std::atoi(value[0].c_str());

    if(args.cmdOptionExists("-center_xy"))
      center_xy = true;

    if (trg_width <= 0.0) trg_width = mesh_width;
    if (trg_height <= 0.0) trg_height = mesh_height;

    if(args.getCmdOption("-shape", value)) {
      if (value[0] == "rect" || value[0] == "rectangle") {
        shape = LensShape::Rect;
      } else if (value[0] == "circle" || value[0] == "ellipse" || value[0] == "disk") {
        shape = LensShape::Circle;
      } else {
        std::cerr << "Invalid -shape value '" << value[0] << "'. Expected 'rect' or 'circle'." << std::endl;
        return false;
      }
    }

    if(args.getCmdOption("-mode", value)) {
      if (value[0] == "refractive" || value[0] == "lens") {
        mode = optics::OpticalMode::Refractive;
      } else if (value[0] == "reflective" || value[0] == "mirror") {
        mode = optics::OpticalMode::Reflective;
      } else {
        std::cerr << "Invalid -mode value '" << value[0] << "'. Expected 'refractive' or 'reflective'." << std::endl;
        return false;
      }
    }

    if(args.getCmdOption("-reflect_angle", value))
      reflect_angle_deg = std::atof(value[0].c_str());

    if(args.getCmdOption("-reflect_azimuth", value))
      reflect_azimuth_deg = std::atof(value[0].c_str());

    if (resolution < 2 || mesh_width <= 0.0 || mesh_height <= 0.0 || focal_l <= 0.0 || thickness <= 0.0) {
      std::cerr << "Invalid geometry parameters: resolution must be >= 2 and dimensions/focal_l/thickness must be > 0." << std::endl;
      return false;
    }

    for (double value : {mesh_width, mesh_height, thickness, focal_l, ior, src_dist, wavelength_nm,
                         trg_width, trg_height, trg_off_x, trg_off_y, reflect_angle_deg, reflect_azimuth_deg,
                         solver_opt.max_ratio, solver_opt.threshold}) {
      if (!std::isfinite(value)) throw std::invalid_argument("Non-finite optical parameter");
    }
    if (reflect_angle_deg < 0.0 || reflect_angle_deg > 75.0)
      throw std::invalid_argument("Reflection angle must be between 0 and 75 degrees");
    if (mode == optics::OpticalMode::Refractive && src_dist > 0 && src_dist <= thickness)
      throw std::invalid_argument("Point source distance must exceed the entrance thickness");
    if (wavelength_nm <= 0 || solver_opt.max_ratio <= 1 || solver_opt.max_iter < 1 || solver_opt.threshold <= 0)
      throw std::invalid_argument("Invalid wavelength, contrast ratio or transport solver settings");
    if (ior <= 1.0 || ior >= 5.0 || src_dist < 0.0 || outer_itr < 1 || trg_width <= 0.0 || trg_height <= 0.0) {
      std::cerr << "Invalid optical parameters: ior must be in (1, 5), src_dist >= 0, outer_itr >= 1." << std::endl;
      return false;
    }

    return true;
  }

  // Helper function to get the final output file path
  std::string get_output_file_path() const
  {
    // Check if output_path ends with .obj (is a full file path)
    if (output_path.length() >= 4 &&
        output_path.substr(output_path.length() - 4) == ".obj") {
      return output_path;
    }

    // Otherwise treat as directory path
    std::string dir_path = output_path;

    // Ensure directory path ends with separator
    if (!dir_path.empty() && dir_path.back() != '/' && dir_path.back() != '\\') {
      dir_path += "/";
    }

    return dir_path + "output.obj";
  }
};

std::vector<double> normalize_vec(std::vector<double> p1) {
    std::vector<double> vec(3);
    double squared_len = 0;
    for (int i=0; i<p1.size(); i++) {
        squared_len += p1[i] * p1[i];
    }

    double len = std::sqrt(squared_len);

    for (int i=0; i<p1.size(); i++) {
        vec[i] = p1[i] / len;
    }

    return vec;
}

void scaleAndTranslatePoints(std::vector<std::vector<double>>& points, double MAX_X, double MAX_Y, double margin) {
    double scaleFactorX = (MAX_X - 2 * margin) / MAX_X;
    double scaleFactorY = (MAX_Y - 2 * margin) / MAX_Y;

    for (auto& point : points) {
        double& x = point[0];
        double& y = point[1];

        x = x * scaleFactorX;
        y = y * scaleFactorY;

        x += margin;
        y += margin;
    }
}

void export_grid_to_svg(std::vector<std::vector<double>> &points, double width, double height, int res_x, int res_y, std::string filename, double stroke_width) {
    std::ofstream svg_file(filename, std::ios::out);
    if (!svg_file.is_open()) {
        std::cerr << "Error: Unable to open file " << filename << std::endl;
    }

    // Write SVG header
    svg_file << "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n";
    svg_file << "<svg width=\"1000\" height=\"" << 1000.0f * (height / width) << "\" xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">\n";

    svg_file << "<rect width=\"100%\" height=\"100%\" fill=\"white\"/>\n";

    for (int j = 0; j < res_y; j++) {
        std::string path_str = "M";
        for (int i = 0; i < res_x; i++) {
            int idx = i + j * res_x;

            const auto& point = points[idx];
            path_str += std::to_string((point[0] / width) * 1000.0f) + "," +
                        std::to_string((point[1] / height) * 1000.0f * (height / width));
            if (i < res_x - 1)
                path_str += "L";
        }
        svg_file << "<path d=\"" << path_str << "\" fill=\"none\" stroke=\"black\" stroke-width=\"" << stroke_width << "\"/>\n";
    }

    for (int j = 0; j < res_x; j++) {
        std::string path_str = "M";
        for (int i = 0; i < res_y; i++) {
            int idx = j + i * res_x;

            const auto& point = points[idx];
            path_str += std::to_string((point[0] / width) * 1000.0f) + "," +
                        std::to_string((point[1] / height) * 1000.0f * (height / width));

            if (i < res_x - 1)
                path_str += "L";
        }
        svg_file << "<path d=\"" << path_str << "\" fill=\"none\" stroke=\"black\" stroke-width=\"" << stroke_width << "\"/>\n";
    }

    // Write SVG footer
    svg_file << "</svg>\n";
    svg_file.close();
}

void export_triangles_to_svg(std::vector<std::vector<double>> &points, std::vector<std::vector<unsigned int>> &triangles, double width, double height, int res_x, int res_y, std::string filename, double stroke_width) {
    std::ofstream svg_file(filename, std::ios::out);
    if (!svg_file.is_open()) {
        std::cerr << "Error: Unable to open file " << filename << std::endl;
    }

    // Write SVG header
    svg_file << "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n";
    svg_file << "<svg width=\"1000\" height=\"" << 1000.0f * (height / width) << "\" xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">\n";

    svg_file << "<rect width=\"100%\" height=\"100%\" fill=\"white\"/>\n";

    // Draw polygons
    for (const auto& polygon : triangles) {
        std::vector<std::vector<double>> poly_points;
        for (const auto& point_idx : polygon) {
            poly_points.push_back(points[point_idx]);
        }

        std::string path_str = "M";
        for (std::size_t j = 0; j < poly_points.size(); ++j) {
            const auto& point = poly_points[j];
            path_str += std::to_string((point[0] / width) * 1000.0f) + "," +
                        std::to_string((point[1] / height) * 1000.0f * (height / width));

            if (j < poly_points.size() - 1)
                path_str += "L";
        }
        path_str += "Z";
        svg_file << "<path d=\"" << path_str << "\" fill=\"none\" stroke=\"black\" stroke-width=\"" << stroke_width << "\"/>\n";
    }

    // Write SVG footer
    svg_file << "</svg>\n";
    svg_file.close();
}


void scalePoints(std::vector<std::vector<double>>& trg_pts, const std::vector<double>& scale, const std::vector<double>& origin) {
    for (std::vector<double>& point : trg_pts) {
        for (size_t j = 0; j < point.size(); ++j) {
            // Scale each dimension relative to the origin
            point[j] = origin[j] + (point[j] - origin[j]) * scale[j];
        }
    }
}

void translatePoints(std::vector<std::vector<double>>& trg_pts, std::vector<double> position_xyz) {
  for (int i = 0; i < trg_pts.size(); i++)
  {
    trg_pts[i][0] += position_xyz[0];
    trg_pts[i][1] += position_xyz[1];
    trg_pts[i][2] += position_xyz[2];
  }
}

// Define the rotation function
void rotatePoints(std::vector<std::vector<double>>& trg_pts, std::vector<double> angle_xyz) {
    double PI = 3.14159265358979323846;

    // Convert angles from degrees to radians
    angle_xyz[0] = angle_xyz[0] * PI / 180.0;
    angle_xyz[1] = angle_xyz[1] * PI / 180.0;
    angle_xyz[2] = angle_xyz[2] * PI / 180.0;

    // Precompute sine and cosine values for each rotation angle
    double cos_x = std::cos(angle_xyz[0]);
    double sin_x = std::sin(angle_xyz[0]);
    double cos_y = std::cos(angle_xyz[1]);
    double sin_y = std::sin(angle_xyz[1]);
    double cos_z = std::cos(angle_xyz[2]);
    double sin_z = std::sin(angle_xyz[2]);

    // Define the rotation matrices for each axis
    std::vector<std::vector<double>> rot_x = {
        {1, 0, 0},
        {0, cos_x, -sin_x},
        {0, sin_x, cos_x}
    };

    std::vector<std::vector<double>> rot_y = {
        {cos_y, 0, sin_y},
        {0, 1, 0},
        {-sin_y, 0, cos_y}
    };

    std::vector<std::vector<double>> rot_z = {
        {cos_z, -sin_z, 0},
        {sin_z, cos_z, 0},
        {0, 0, 1}
    };

    // Apply rotation to each point in the point cloud
    for (std::vector<double>& point : trg_pts) {
        // Extract x, y, z for clarity
        double x = point[0];
        double y = point[1];
        double z = point[2];

        // Rotate around x-axis
        double new_y = rot_x[1][1] * y + rot_x[1][2] * z;
        double new_z = rot_x[2][1] * y + rot_x[2][2] * z;
        y = new_y;
        z = new_z;

        // Rotate around y-axis
        double new_x = rot_y[0][0] * x + rot_y[0][2] * z;
        new_z = rot_y[2][0] * x + rot_y[2][2] * z;
        x = new_x;
        z = new_z;

        // Rotate around z-axis
        new_x = rot_z[0][0] * x + rot_z[0][1] * y;
        new_y = rot_z[1][0] * x + rot_z[1][1] * y;
        x = new_x;
        y = new_y;

        // Update the point with the rotated coordinates
        point[0] = x;
        point[1] = y;
        point[2] = z;
    }
}

TransportMap runOptimalTransport(MatrixXd &density, CLIopts &opts) {
  GridBasedTransportSolver otsolver;
  otsolver.set_verbose_level(opts.verbose_level-1);

  if(opts.verbose_level>=1)
    std::cout << "Generate transport map...\n";

  if(density.maxCoeff()>1.)
    density = density / density.maxCoeff(); //normalize

  BenchTimer t_solver_init, t_solver_compute, t_generate_uniform;

  t_solver_init.start();
  otsolver.init(static_cast<int>(density.rows()));
  t_solver_init.stop();

  std::cout << "init\n";

  t_solver_compute.start();
  TransportMap tmap_src = otsolver.solve(vec(density), opts.solver_opt);
  t_solver_compute.stop();

  std::cout << "STATS solver -- init: " << t_solver_init.value(REAL_TIMER) << "s  solve: " << t_solver_compute.value(REAL_TIMER) << "s\n";

  return tmap_src;
}

// OT face(x,y) is stored at x*N+y. Eigen is column-major and CImg input
// is (column,row). Both physical XY axes are negated by the solid exporter:
// +X is right and +Y is up, so image row 0 corresponds to internal y=0.
static MatrixXd opticalDensity(const MatrixXd &image) {
  if (image.rows() < 8 || !image.allFinite() || image.minCoeff() < 0 || image.maxCoeff() <= 0)
    throw std::invalid_argument("Images must be at least 8x8 with finite nonnegative intensity and positive power");
  return image.transpose().rowwise().reverse();
}

static MatrixXd diskDensity(int size, const MatrixXd *image) {
  MatrixXd density(size, size);
  for (int x = 0; x < size; ++x) {
    const double u = (2.*x + 1.) / size - 1.;
    for (int y = 0; y < size; ++y) {
      const double v = (2.*y + 1.) / size - 1.;
      const double a = std::sqrt(1. - 0.5*v*v), b = std::sqrt(1. - 0.5*u*u);
      const double jac = (1. - 0.5*(u*u+v*v)) / (a*b);
      if (image) {
        const int nx = int(image->cols()), ny = int(image->rows());
        density(y,x) = jac * (*image)(std::min(ny-1, int((1.+v*b)*ny/2)),
                                      std::min(nx-1, int((1.+u*a)*nx/2)));
      } else density(y,x) = jac;
    }
  }
  return density;
}

// A flat triangle refracts a bundle, not just its vertices. Sample at the
// centroid, without the old 1/res inset that cropped the edges of the image.
static std::vector<Vector2d> aimFacets(const Mesh &mesh, const MatrixXd &target,
                                       const MatrixXd &source, CLIopts &opts) {
  std::vector<Vector2d> goals;
  goals.reserve(mesh.triangles.size());
  for (const auto &tri : mesh.triangles) {
    Vector2d p = Vector2d::Zero();
    for (unsigned int i : tri) p += Vector2d(i % mesh.res_x, i / mesh.res_x);
    goals.push_back(p / (3. * (mesh.res_x-1)));
  }
  MatrixXd dst = opticalDensity(target);
  if (!opts.uniform_src || opts.shape == LensShape::Circle) {
    MatrixXd src;
    if (!opts.uniform_src) src = opticalDensity(source);
    if (opts.shape == LensShape::Circle)
      src = diskDensity(int(std::max(dst.rows(), src.rows())), opts.uniform_src ? nullptr : &src);
    auto forward = runOptimalTransport(src, opts);
    forward.init_forward();
    for (auto &p : goals) {
      p = forward.fwd(p);
      if (!p.allFinite()) throw std::runtime_error("Source transport map query failed");
    }
  }
  auto dest = runOptimalTransport(dst, opts);
  dest.init_inverse();
  const Vector2d offset(opts.trg_off_x, opts.trg_off_y);
  const Vector2d screen(opts.trg_width, opts.trg_height);
  for (auto &p : goals) {
    p = dest.inv(p);
    if (!p.allFinite()) throw std::runtime_error("Inverse transport map query failed; try a lower contrast ratio");
    p = (offset + (Vector2d::Constant(0.5)-p).cwiseProduct(screen)) / std::max(opts.mesh_width,opts.mesh_height);
  }
  return goals;
}

int main(int argc, char** argv) try
{
  setlocale(LC_ALL,"C");

  // parse comand line options
  InputParser input(argc, argv);

  MatrixXd density_src;
  MatrixXd density_trg;


  if(input.cmdOptionExists("-help") || input.cmdOptionExists("-h")){
    output_usage();
    return 0;
  }

  CLIopts opts;
  if(!opts.load(input)){
    std::cerr << "invalid input" << std::endl;
    output_usage();
    return EXIT_FAILURE;
  }

  if (!opts.uniform_src) {
    // load source image. TODO: assume uniform density if no image is loaded
    if(!load_input_density(opts.filename_src, density_src))
    {
      std::cout << "Failed to load input \"" << opts.filename_src << "\" -> abort.";
      exit(EXIT_FAILURE);
    }
  }

  // load the target image
  if(!load_input_density(opts.filename_trg, density_trg))
  {
    std::cout << "Failed to load input \"" << opts.filename_trg << "\" -> abort.";
    exit(EXIT_FAILURE);
  }

  const double solve_scale = std::max(opts.mesh_width, opts.mesh_height);
  Mesh mesh(opts.mesh_width / solve_scale, opts.mesh_height / solve_scale,
            opts.resolution, opts.resolution, opts.shape);
  const auto goals = aimFacets(mesh, density_trg, density_src, opts);
  const double r = opts.ior;
  const double aperture = std::min(opts.mesh_width, opts.mesh_height);
  const double fnum = (aperture > 0.0) ? (opts.focal_l / aperture) : 0.0;
  std::cout << "OPTICS: mode=" << (opts.mode == optics::OpticalMode::Reflective ? "reflective" : "refractive")
            << " shape=" << (opts.shape == LensShape::Circle ? "circle" : "rect")
            << " lens=" << opts.mesh_width << "x" << opts.mesh_height << " mm"
            << " thickness=" << opts.thickness << " mm"
            << " f=" << opts.focal_l << " mm"
            << " f/#=" << fnum
            << " n=" << r
            << " material=" << (opts.material.empty() ? "CUSTOM" : opts.material)
            << " wl=" << opts.wavelength_nm << "nm"
            << " src_dist=" << opts.src_dist << " mm"
            << " target=" << opts.trg_width << "x" << opts.trg_height << " mm"
            << " offset=(" << opts.trg_off_x << "," << opts.trg_off_y << ") mm";
  if (opts.mode == optics::OpticalMode::Reflective) {
    std::cout << " reflect_angle=" << opts.reflect_angle_deg << "deg"
              << " reflect_azimuth=" << opts.reflect_azimuth_deg << "deg";
  }
  std::cout << " outer_itr=" << opts.outer_itr << std::endl;

  optics::FacetFit(mesh).solve(mesh, goals, opts.focal_l / solve_scale,
                              opts.thickness / solve_scale, opts.src_dist / solve_scale,
                              r, opts.outer_itr, opts.mode,
                              opts.reflect_angle_deg, opts.reflect_azimuth_deg);

  // Scale solved unit-scale surface back to exact physical dimensions (mm).
  // Preserves every surface normal to full floating-point precision.
  for (auto &pt : mesh.source_points) {
    pt[0] *= solve_scale;
    pt[1] *= solve_scale;
    pt[2] *= solve_scale;
  }
  mesh.width = opts.mesh_width;
  mesh.height = opts.mesh_height;

  // save obj (with optical metadata header)
  std::string final_output_path = opts.get_output_file_path();
  mesh.save_solid_obj_source(opts.thickness, final_output_path, opts.center_xy,
                             opts.focal_l, opts.ior, opts.src_dist,
                             opts.trg_width, opts.trg_height,
                             opts.trg_off_x, opts.trg_off_y,
                             opts.material, opts.wavelength_nm,
                             opts.mode == optics::OpticalMode::Reflective,
                             opts.reflect_angle_deg, opts.reflect_azimuth_deg);
  std::cout << "\033[1;32m" << "Exported 3d model as " << final_output_path << " relative to this executable." << "\033[0m" << std::endl;

  if (!opts.stl_output.empty()) {
    mesh.save_solid_stl_source(opts.thickness, opts.stl_output, true);
    std::cout << "Exported Zemax-compatible binary STL: " << opts.stl_output << std::endl;
  }

  if (!opts.detector.empty()) {
    if (density_trg.rows() > 2048) throw std::invalid_argument("Detector prediction supports at most 2048 pixels per side");
    optics::predict(opts.stl_output, opts.detector,
                    {opts.trg_width, opts.trg_height, opts.trg_off_x, opts.trg_off_y, opts.focal_l,
                     opts.ior, opts.thickness, opts.src_dist, opts.mode,
                     opts.reflect_angle_deg, opts.reflect_azimuth_deg}, opts.mesh_width, opts.mesh_height,
                    density_trg, density_src);
  }
  if (!opts.zemax_dat.empty()) {
    mesh.save_zemax_grid_sag(opts.zemax_dat, opts.thickness, opts.focal_l, opts.ior, 0);
    std::cout << "Exported Zemax Grid Sag DAT (mm): " << opts.zemax_dat << std::endl;
  }
  return EXIT_SUCCESS;
} catch (const std::exception &error) {
  std::cerr << "Error: " << error.what() << std::endl;
  return EXIT_FAILURE;
}
