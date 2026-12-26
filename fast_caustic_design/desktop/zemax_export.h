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
    bool weightedSource = false;
    int detectorPixels = 256;       // Detector resolution per side
};

// Export inputs and a standalone builder; no OpticStudio run happens in Qt.
bool exportZemaxProjectPackage(const QString &destinationDir,
                               const ZemaxExportOptions &options,
                               QString *error = nullptr);
