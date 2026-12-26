"""Standalone OpticStudio builder. No live document is edited."""
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent


def install(src, directory):
    # Do not replace files used by earlier OpticStudio projects.
    digest = hashlib.sha256(src.read_bytes()).hexdigest()[:20]
    dest = directory / ("caustic_" + digest + src.suffix)
    directory.mkdir(parents=True, exist_ok=True)
    if not dest.exists():
        with src.open('rb') as inp, dest.open('xb') as out:
            shutil.copyfileobj(inp, out)
    if not dest.samefile(src) and dest.read_bytes() != src.read_bytes():
        raise IOError(f'CAD/source copy mismatch: {dest}')
    return dest.name


def compare(flux, target):
    if flux.shape != target.shape:
        raise ValueError('Detector and prepared target sizes differ')
    for a in (flux, target):
        if not np.isfinite(a).all() or a.min() < 0 or not a.sum() > 0:
            raise ValueError('Invalid data or no light on detector')
    ref, actual = target / target.sum(), flux / flux.sum()
    diff = np.abs(ref - actual)
    corr = None
    if np.ptp(actual) and np.ptp(ref):
        corr = float(np.corrcoef(ref.ravel(), actual.ravel())[0, 1])
    return dict(totalVariation=float(diff.sum()/2), correlation=corr,
                receivedFlux=float(flux.sum())), actual/ref.max(), diff/ref.max()


def lens_index(nce, size):
    # Import after ZOSPy has initialized the CLR. GetIndex needs a sized Double[].
    from System import Array, Double
    indices = Array[Double](size)
    result = nce.GetIndex(2, size, indices)
    if isinstance(result, tuple):
        result, indices = result
    if indices is None or len(indices) != size or not result:
        raise RuntimeError(f'GetIndex failed for lens 2 ({size} wavelengths): {result}')
    actual = float(indices[0])
    if not math.isfinite(actual) or actual <= 1:
        raise RuntimeError('Cannot read back the lens index')
    return actual


def build(sys, zp, c, out):
    sys.new()
    if not sys.make_nonsequential():
        raise RuntimeError('Cannot create a new non-sequential system')
    units = sys.SystemData.Units
    units.LensUnits = zp.constants.SystemData.ZemaxSystemUnits.Millimeters
    units.SourceUnits = zp.constants.SystemData.ZemaxSourceUnits.Watts
    waves = sys.SystemData.Wavelengths
    if waves.NumberOfWavelengths != 1:
        raise RuntimeError('A single wavelength is required')
    waves.GetWavelength(1).Wavelength = c['wavelengthNm']/1000
    objects = Path(sys.TheApplication.ObjectsDir)
    cad = install(HERE/'caustic_lens.stl', objects/'CAD Files')
    nce = sys.NCE
    types = zp.constants.Editors.NCE.ObjectType
    while nce.NumberOfObjects < 3:
        before = nce.NumberOfObjects
        nce.InsertNewObjectAt(before + 1)
        if nce.NumberOfObjects != before + 1:
            raise RuntimeError('Cannot insert NSC row')
    if nce.NumberOfObjects != 3:
        raise RuntimeError('Expected a new empty NSC system')

    def make(i, kind, name=None):
        row = nce.GetObjectAt(i)
        settings = row.GetObjectTypeSettings(kind)
        if name:
            settings.FileName1 = name
        row.ChangeType(settings)
        if row.Type != kind:
            raise RuntimeError(f'Cannot set object {i}: {kind}')
        return row, row.ObjectData

    rays = c['analysisRays']
    if c['weightedSource']:
        path = HERE/'detector_source.DAT'
        with path.open('rb') as stream:
            version, rays = struct.unpack('<II', stream.read(8))
        if version != 1010 or not rays or path.stat().st_size != 208 + 28*rays:
            raise ValueError('Invalid launch file')
        name = install(path, objects/'Sources'/'Source Files')
        source, light = make(1, types.SourceFile, name)
        light.Randomize = False
    else:
        source, light = make(1, types.SourceEllipse if c['shape']=='circle' else types.SourceRectangle)
        light.XHalfWidth = c['lensWidthMm']/2
        light.YHalfWidth = c['lensHeightMm']/2
        light.SourceDistance = 0.0
        light.CosineExponent = 0.0
    source.ZPosition = c['sourceZMm']
    light.NumberOfLayoutRays = min(rays, c['layoutRays'])
    light.NumberOfAnalysisRays = rays
    light.Power = 1.0
    light.WaveNumber = 1
    lens, solid = make(2, types.CADPartSTL, cad)
    lens.XPosition = lens.YPosition = lens.ZPosition = 0.0
    lens.TiltAboutX = lens.TiltAboutY = lens.TiltAboutZ = 0.0
    solid.Scale = 1.0
    solid.IsVolume = True
    if not solid.IsVolume:
        raise RuntimeError('STL must be a refractive volume')
    # Fit a monochromatic surrogate. IndexNd is not n(lambda).
    desired = c['refractiveIndex']
    actual = None
    nd = desired
    for _ in range(8):
        zp.solvers.material_model(lens.MaterialCell, nd, 50.0, 0.0)
        sys.update_status()
        actual = lens_index(nce, waves.NumberOfWavelengths)
        if abs(actual - desired) < 1e-6:
            break
        nd += desired - actual
    else:
        raise RuntimeError(f'Index mismatch: {actual} vs {desired}')
    detector, screen = make(3, types.DetectorRectangle)
    detector.XPosition = c['targetOffsetXMm']
    detector.YPosition = c['targetOffsetYMm']
    detector.ZPosition = c['focalLengthMm']
    screen.XHalfWidth = c['targetWidthMm']/2
    screen.YHalfWidth = c['targetHeightMm']/2
    n = c['detectorPixels']
    screen.NumberXPixels = n
    screen.NumberYPixels = n
    screen.Smoothing = 0
    screen.FrontOnly = 0
    sys.save_as(str(out/'caustic_project.zmx'))
    trace = sys.Tools.OpenNSCRayTrace()
    try:
        trace.ClearDetectors(0)
        trace.SplitNSCRays = False
        trace.ScatterNSCRays = False
        trace.UsePolarization = False
        trace.IgnoreErrors = False
        trace.RunAndWaitForCompletion()
        if not trace.Succeeded:
            raise RuntimeError(trace.ErrorMessage)
    finally:
        trace.Close()
    flux = np.empty((n,n))
    for i in range(n*n):
        ok, value = nce.GetDetectorData(3, i+1, 0)
        if not ok:
            raise RuntimeError(f'Cannot read pixel {i+1}')
        flux[n-1-i//n, i%n] = value  # bottom-left first -> PNG top-left first
    np.savetxt(out/'zemax_detector.csv', flux, delimiter=',')
    target = np.asarray(Image.open(HERE/'target.png').convert('L'), dtype=float)
    stats, image, error = compare(flux, target)
    for name, data in [('detector', image), ('error', error)]:
        Image.fromarray(np.clip(255*data,0,255).astype('uint8')).save(out/f'zemax_{name}.png')
    stats.update(index=actual, analysisRays=rays, wavelengthNm=c['wavelengthNm'])
    result = json.dumps(stats, indent=2, allow_nan=False)
    (out/'zemax_metrics.json').write_text(result, encoding='utf-8')
    print(result)


if __name__ == '__main__':
    import zospy as zp
    from tempfile import mkdtemp
    config = json.loads((HERE/'caustic_project_config.json').read_text(encoding='utf-8'))
    output = Path(mkdtemp(prefix='trace_', dir=HERE))
    print(output)
    zos = zp.ZOS()
    system = zos.connect(mode='standalone')
    try:
        build(system, zp, config, output)
    finally:
        zos.disconnect()
