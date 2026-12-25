#pragma once
#include <QString>
#include "design.h"

struct ZemaxExportOptions {
    DesignSettings settings;
    double abbeNumber = 45.0;       // V_d for MODEL glass fallback
    QString materialCatalog;        // e.g. "SCHOTT", "PLASTICS", "3D_PRINT"
    QString objSourcePath;          // Generated output.obj
    QString stlSourcePath;          // Generated output.stl
    QString datSourcePath;          // Generated zemax_grid_sag.dat
    int analysisRays = 1000000;     // Rays for crisp caustic detector image
    int layoutRays = 40;            // Rays for 3D layout preview
    int detectorPixels = 256;       // Detector resolution per side
};

// Export a complete self-contained Zemax OpticStudio project folder:
//   - caustic_lens.stl           (watertight binary STL for CAD Part: STL)
//   - caustic_lens.obj           (centered solid OBJ with optical metadata)
//   - caustic_lens_grid_sag.dat  (Sequential Mode Grid Sag surface, mm)
//   - build_caustic_project.ZPL  (Zemax ZPL macro: builds & ray-traces whole scene)
//   - build_caustic_project.py   (ZOS-API Python script: builds & saves .zmx)
//   - caustic_project_config.json (machine-readable parameters)
//   - README_ZEMAX.txt           (step-by-step OpticStudio instructions)
bool exportZemaxProjectPackage(const QString &destinationDir,
                               const ZemaxExportOptions &options,
                               QString *error = nullptr);
