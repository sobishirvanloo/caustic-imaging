"""Standalone OpticStudio builder. No live document is edited."""
import argparse
import hashlib
import html
import json
import math
import os
from pathlib import Path
import shutil
import struct
import sys
import time
import numpy as np
from PIL import Image, ImageDraw, ImageFont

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


def _load_font(size):
    for name in ('DejaVuSans.ttf', 'arial.ttf', 'segoeui.ttf'):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            continue
    return ImageFont.load_default()


def save_comparison_and_report(out, here, c, stats, target, actual_img, error_img):
    """Create a side-by-side comparison PNG, HTML report, and latest_trace.txt."""
    panels = [('Target (input)', target / max(float(target.max()), 1e-12))]
    predicted_path = here / 'detector.png'
    has_predicted = predicted_path.is_file()
    if has_predicted:
        pred = np.asarray(Image.open(predicted_path).convert('L'), dtype=float)
        if pred.shape == target.shape:
            panels.append(('Predicted (STL)', pred / max(float(pred.max()), 1e-12)))
        else:
            has_predicted = False
    panels.append(('Zemax Detector', actual_img))
    panels.append(('Error |Δ|', error_img))

    # Build crisp dark-slate comparison strip matching the desktop UI theme
    tile = 256
    pad = 16
    top = 56
    bottom = 38
    width = pad + len(panels) * (tile + pad)
    height = top + tile + bottom
    canvas = Image.new('RGB', (width, height), (19, 23, 29))  # #13171d
    draw = ImageDraw.Draw(canvas)
    title_font = _load_font(16)
    label_font = _load_font(13)

    corr_txt = f"{stats['correlation']:.4f}" if stats.get('correlation') is not None else 'N/A'
    mat_txt = c.get('materialName', 'MODEL')
    header = (f"Caustic Zemax Verification  |  {mat_txt}  |  "
              f"n({stats['wavelengthNm']:.1f} nm) = {stats['index']:.5f}  |  "
              f"f = {c.get('focalLengthMm', 0):.1f} mm")
    draw.text((pad, 14), header, fill=(229, 234, 240), font=title_font)

    for idx, (label, arr) in enumerate(panels):
        x0 = pad + idx * (tile + pad)
        y0 = top
        u8 = np.clip(255.0 * arr, 0, 255).astype('uint8')
        tile_img = Image.fromarray(u8, mode='L').resize((tile, tile), Image.Resampling.NEAREST).convert('RGB')
        canvas.paste(tile_img, (x0, y0))
        draw.rectangle([x0 - 1, y0 - 1, x0 + tile, y0 + tile], outline=(49, 60, 73), width=1)
        draw.text((x0, y0 + tile + 10), label, fill=(155, 168, 182), font=label_font)

    footer = (f"TV = {stats['totalVariation']:.4f}   |   Corr = {corr_txt}   |   "
              f"Flux = {stats['receivedFlux']:.4f} W   |   Rays = {stats['analysisRays']:,}")
    # Place footer neatly in upper-right if space allows, otherwise bottom-right
    bbox = draw.textbbox((0, 0), footer, font=label_font)
    fw = bbox[2] - bbox[0]
    if fw + pad < width - 200:
        draw.text((width - pad - fw, 36), footer, fill=(60, 196, 124), font=label_font)
    else:
        draw.text((pad, 36), footer, fill=(60, 196, 124), font=label_font)

    comp_path = out / 'zemax_comparison.png'
    canvas.save(comp_path)

    # Copy target/predicted into out so the HTML report is 100% self-contained
    Image.fromarray(np.clip(255.0 * (target / max(float(target.max()), 1e-12)), 0, 255).astype('uint8')).save(out / 'target_preview.png')
    pred_card = ''
    if has_predicted:
        shutil.copy2(predicted_path, out / 'predicted_detector.png')
        pred_card = '<div class="card"><h3>Predicted (STL)</h3><img src="predicted_detector.png" alt="Predicted"></div>'

    mat_esc = html.escape(str(mat_txt))
    shape_esc = html.escape(str(c.get('shape', 'rect')))
    zmx_esc = html.escape(str(out / 'caustic_project.zmx'))
    csv_esc = html.escape(str(out / 'zemax_detector.csv'))
    report_html = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Caustic Zemax Report</title>
<style>
  body {{ font-family: "Segoe UI", system-ui, sans-serif; background:#13171d; color:#e5eaf0; margin:0; padding:24px; }}
  .wrap {{ max-width:1180px; margin:0 auto; }}
  h1 {{ margin:0 0 6px; font-size:22px; }}
  .sub {{ color:#9ba8b6; margin-bottom:18px; font-size:13px; }}
  .stats {{ display:grid; grid-template-columns:repeat(auto-fit,minmax(165px,1fr)); gap:10px; margin-bottom:18px; }}
  .stat {{ background:#1b2129; border:1px solid #313c49; border-radius:10px; padding:12px 14px; }}
  .stat .k {{ color:#9ba8b6; font-size:11px; text-transform:uppercase; letter-spacing:.6px; }}
  .stat .v {{ font-size:18px; font-weight:700; margin-top:4px; color:#e5eaf0; }}
  .grid {{ display:grid; grid-template-columns:repeat(auto-fit,minmax(220px,1fr)); gap:12px; margin-bottom:18px; }}
  .card {{ background:#1b2129; border:1px solid #313c49; border-radius:10px; padding:12px; text-align:center; }}
  .card h3 {{ margin:0 0 10px; font-size:13px; color:#9ba8b6; }}
  .card img {{ width:100%; height:auto; image-rendering:pixelated; border:1px solid #313c49; border-radius:6px; background:#0f1318; }}
  .files {{ background:#1b2129; border:1px solid #313c49; border-radius:10px; padding:14px; font-size:13px; color:#cfd8e2; }}
  code {{ background:#0f1318; padding:2px 6px; border-radius:4px; color:#4aaeea; }}
</style>
</head>
<body>
<div class="wrap">
  <h1>Caustic Zemax Verification Report</h1>
  <div class="sub">{mat_esc} &middot; {shape_esc} {c.get('lensWidthMm', 0):.2f} &times; {c.get('lensHeightMm', 0):.2f} mm &middot; f = {c.get('focalLengthMm', 0):.2f} mm &middot; &lambda; = {stats['wavelengthNm']:.1f} nm</div>
  <div class="stats">
    <div class="stat"><div class="k">Total Variation</div><div class="v">{stats['totalVariation']:.4f}</div></div>
    <div class="stat"><div class="k">Correlation</div><div class="v">{corr_txt}</div></div>
    <div class="stat"><div class="k">Received Flux</div><div class="v">{stats['receivedFlux']:.4f} W</div></div>
    <div class="stat"><div class="k">Index n(&lambda;)</div><div class="v">{stats['index']:.5f}</div></div>
    <div class="stat"><div class="k">Analysis Rays</div><div class="v">{stats['analysisRays']:,}</div></div>
  </div>
  <div class="grid">
    <div class="card"><h3>Target (input)</h3><img src="target_preview.png" alt="Target"></div>
    {pred_card}
    <div class="card"><h3>Zemax Detector</h3><img src="zemax_detector.png" alt="Zemax Detector"></div>
    <div class="card"><h3>Error |&Delta;|</h3><img src="zemax_error.png" alt="Error"></div>
  </div>
  <div class="files">
    <div><strong>Zemax Project:</strong> <code>{zmx_esc}</code></div>
    <div style="margin-top:6px;"><strong>Detector CSV:</strong> <code>{csv_esc}</code></div>
    <div style="margin-top:6px;"><strong>Comparison PNG:</strong> <code>{html.escape(str(comp_path))}</code></div>
  </div>
</div>
</body>
</html>
"""
    report_path = out / 'zemax_report.html'
    report_path.write_text(report_html, encoding='utf-8')
    (here / 'latest_trace.txt').write_text(str(out) + '\n', encoding='utf-8')
    return comp_path, report_path


def open_outputs(report_path, zmx_path, open_zmx=False):
    if os.environ.get('CAUSTIC_NO_OPEN') == '1' or sys.platform != 'win32':
        return
    try:
        os.startfile(str(report_path))
    except OSError as exc:
        print(f'Note: could not open report automatically: {exc}')
    if open_zmx and zmx_path.is_file():
        try:
            os.startfile(str(zmx_path))
        except OSError as exc:
            print(f'Note: could not open OpticStudio project automatically: {exc}')


def _euler_xyz_deg(u, v, d):
    # R = Rz(rz) @ Ry(ry) @ Rx(rx) with columns [u, v, d] (OpticStudio NSC Order=0)
    ry = math.asin(max(-1.0, min(1.0, -u[2])))
    if abs(math.cos(ry)) > 1e-6:
        rx = math.atan2(v[2], d[2])
        rz = math.atan2(u[1], u[0])
    else:
        rx = math.atan2(-d[1], v[1])
        rz = 0.0
    return math.degrees(rx), math.degrees(ry), math.degrees(rz)


def build(sys_obj, zp, c, out, open_results=False, open_zmx=False, rays_override=None):
    print('[1/5] Creating Non-Sequential OpticStudio system...')
    sys_obj.new()
    if not sys_obj.make_nonsequential():
        raise RuntimeError('Cannot create a new non-sequential system')
    units = sys_obj.SystemData.Units
    units.LensUnits = zp.constants.SystemData.ZemaxSystemUnits.Millimeters
    units.SourceUnits = zp.constants.SystemData.ZemaxSourceUnits.Watts
    waves = sys_obj.SystemData.Wavelengths
    if waves.NumberOfWavelengths != 1:
        raise RuntimeError('A single wavelength is required')
    waves.GetWavelength(1).Wavelength = c['wavelengthNm']/1000
    objects = Path(sys_obj.TheApplication.ObjectsDir)
    cad = install(HERE/'caustic_lens.stl', objects/'CAD Files')
    nce = sys_obj.NCE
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

    print('[2/5] Configuring source, optical surface, and detector...')
    is_reflective = c.get('opticalMode', 'refractive') == 'reflective'
    theta_deg = float(c.get('reflectAngleDeg', 0.0))
    phi_deg = float(c.get('reflectAzimuthDeg', 0.0))
    th, ph = math.radians(theta_deg), math.radians(phi_deg)
    ct, st, cp, sp = math.cos(th), math.sin(th), math.cos(ph), math.sin(ph)
    d_vec = (st * cp, st * sp, ct)
    u0 = (ct * cp, ct * sp, -st)
    v0 = (-sp, cp, 0.0)
    # Untwist detector basis by -phi around d to match ReflectFrame (zero-curl at all azimuths)
    u_vec = tuple(cp * u0[k] - sp * v0[k] for k in range(3))
    v_vec = tuple(sp * u0[k] + cp * v0[k] for k in range(3))
    s0_vec = (-st * cp, -st * sp, ct)
    det_rx, det_ry, det_rz = _euler_xyz_deg(u_vec, v_vec, d_vec)

    rays = c['analysisRays']
    if rays_override is not None and not c['weightedSource']:
        if rays_override < 1:
            raise ValueError('rays_override must be positive')
        rays = int(rays_override)
    if c['weightedSource']:
        path = HERE/'detector_source.DAT'
        with path.open('rb') as stream:
            version, rays = struct.unpack('<II', stream.read(8))
        if version != 1010 or not rays or path.stat().st_size != 208 + 28*rays:
            raise ValueError('Invalid launch file')
        name = install(path, objects/'Sources'/'Source Files')
        source, light = make(1, types.SourceFile, name)
        light.Randomize = False
        source.XPosition = source.YPosition = 0.0
        source.ZPosition = 0.0 if is_reflective else c['sourceZMm']
        source.TiltAboutX = source.TiltAboutY = source.TiltAboutZ = 0.0
    elif is_reflective:
        # Uniform collimated on-axis (0 deg) mirror: source sits on +Z firing along -Z
        source, light = make(1, types.SourceEllipse if c['shape'] == 'circle' else types.SourceRectangle)
        light.XHalfWidth = c['lensWidthMm'] / 2
        light.YHalfWidth = c['lensHeightMm'] / 2
        light.SourceDistance = 0.0
        light.CosineExponent = 0.0
        dist = max(20.0, c['minThicknessMm'] * 4.0, max(c['lensWidthMm'], c['lensHeightMm']) * 1.2)
        source.XPosition = dist * s0_vec[0]
        source.YPosition = dist * s0_vec[1]
        source.ZPosition = dist * s0_vec[2]
        source.TiltAboutX = 180.0
        source.TiltAboutY = -theta_deg
        source.TiltAboutZ = phi_deg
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
    if is_reflective:
        lens.Material = 'MIRROR'
        actual = 1.0
    else:
        # Fit a monochromatic surrogate. IndexNd is not n(lambda).
        desired = c['refractiveIndex']
        actual = None
        nd = desired
        for _ in range(8):
            zp.solvers.material_model(lens.MaterialCell, nd, 50.0, 0.0)
            sys_obj.update_status()
            actual = lens_index(nce, waves.NumberOfWavelengths)
            if abs(actual - desired) < 1e-6:
                break
            nd += desired - actual
        else:
            raise RuntimeError(f'Index mismatch: {actual} vs {desired}')
    detector, screen = make(3, types.DetectorRectangle)
    if is_reflective:
        ox, oy, f_mm = c['targetOffsetXMm'], c['targetOffsetYMm'], c['focalLengthMm']
        detector.XPosition = f_mm * d_vec[0] + ox * u_vec[0] + oy * v_vec[0]
        detector.YPosition = f_mm * d_vec[1] + ox * u_vec[1] + oy * v_vec[1]
        detector.ZPosition = f_mm * d_vec[2] + ox * u_vec[2] + oy * v_vec[2]
        detector.TiltAboutX = det_rx
        detector.TiltAboutY = det_ry
        detector.TiltAboutZ = det_rz
    else:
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
    zmx_path = out/'caustic_project.zmx'
    sys_obj.save_as(str(zmx_path))

    print(f'[3/5] Running Non-Sequential ray trace ({rays:,} rays)...', flush=True)
    trace = sys_obj.Tools.OpenNSCRayTrace()
    try:
        trace.ClearDetectors(0)
        trace.SplitNSCRays = False
        trace.ScatterNSCRays = False
        trace.UsePolarization = False
        trace.IgnoreErrors = False
        if hasattr(trace, 'NumberOfCores'):
            try:
                trace.NumberOfCores = max(1, os.cpu_count() or 1)
            except Exception:
                pass
        start = time.monotonic()
        if hasattr(trace, 'Run') and hasattr(trace, 'IsRunning'):
            trace.Run()
            last_pct = -1
            last_beat = start
            while trace.IsRunning:
                pct = int(getattr(trace, 'Progress', 0))
                now = time.monotonic()
                elapsed = now - start
                if pct != last_pct or (now - last_beat) >= 10.0:
                    print(f'      Ray trace progress: {pct}% ({elapsed:.0f}s elapsed)', flush=True)
                    last_pct = pct
                    last_beat = now
                time.sleep(0.5)
            if hasattr(trace, 'WaitForCompletion'):
                trace.WaitForCompletion()
        else:
            trace.RunAndWaitForCompletion()
        print(f'      Ray trace finished in {time.monotonic() - start:.1f}s', flush=True)
        if not trace.Succeeded:
            raise RuntimeError(trace.ErrorMessage)
    finally:
        trace.Close()
    # Save again after tracing so detector results are saved alongside caustic_project.zmx.
    sys_obj.save_as(str(zmx_path))

    print('[4/5] Reading detector data and computing verification metrics...')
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
    _, report_path = save_comparison_and_report(out, HERE, c, stats, target, image, error)
    print('[5/5] Done! Report saved to:', report_path)
    print(result)
    if open_results:
        open_outputs(report_path, zmx_path, open_zmx=open_zmx)


if __name__ == '__main__':
    import zospy as zp
    from tempfile import mkdtemp
    parser = argparse.ArgumentParser(description='Build, trace, and report a Zemax caustic lens project.')
    parser.add_argument('--no-open', action='store_true', help='Do not auto-open the report or OpticStudio project.')
    parser.add_argument('--open-zmx', action='store_true', help='Also open caustic_project.zmx in OpticStudio when finished.')
    parser.add_argument('--rays', type=int, default=None, help='Override analysis ray count for non-file sources.')
    args = parser.parse_args()
    config = json.loads((HERE/'caustic_project_config.json').read_text(encoding='utf-8'))
    output = Path(mkdtemp(prefix='trace_', dir=HERE))
    print('Output folder:', output, flush=True)
    zos = zp.ZOS()
    system = zos.connect(mode='standalone')
    try:
        build(system, zp, config, output,
              open_results=not args.no_open,
              open_zmx=args.open_zmx,
              rays_override=args.rays)
    finally:
        zos.disconnect()
