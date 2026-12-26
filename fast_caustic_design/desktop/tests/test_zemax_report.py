"""Unit tests for automated Zemax report, comparison PNG, and post-trace save."""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
from PIL import Image

from desktop import build_caustic_project as builder


class ZemaxAutomationTest(unittest.TestCase):
    def test_comparison_and_html_report_with_and_without_predicted(self):
        rng = np.random.default_rng(7)
        target = (rng.uniform(0.1, 1.0, (16, 16)) * 255).astype(np.float64)
        flux = target * 0.9 + 5.0
        stats, actual, err = builder.compare(flux, target)
        stats.update(index=1.54, analysisRays=1024, wavelengthNm=532.0)
        cfg = {
            'materialName': 'SLA<Clear>&Test',
            'shape': 'circle',
            'lensWidthMm': 50.0,
            'lensHeightMm': 50.0,
            'focalLengthMm': 100.0,
        }

        for include_pred, expected_panels in ((False, 3), (True, 4)):
            with tempfile.TemporaryDirectory() as tmp:
                here = Path(tmp)
                out = here / 'trace_test'
                out.mkdir()
                if include_pred:
                    Image.fromarray(np.clip(target, 0, 255).astype('uint8')).save(here / 'detector.png')
                comp, report = builder.save_comparison_and_report(
                    out, here, cfg, stats, target, actual, err)
                self.assertTrue(comp.is_file())
                self.assertTrue(report.is_file())
                self.assertEqual((here / 'latest_trace.txt').read_text(encoding='utf-8').strip(), str(out))
                with Image.open(comp) as img:
                    expected_w = 16 + expected_panels * (256 + 16)
                    self.assertEqual(img.size, (expected_w, 56 + 256 + 38))
                html_text = report.read_text(encoding='utf-8')
                self.assertIn('SLA&lt;Clear&gt;&amp;Test', html_text)
                self.assertNotIn('SLA<Clear>&Test', html_text)
                self.assertEqual((out / 'predicted_detector.png').is_file(), include_pred)

    def test_open_outputs_respects_no_open_env(self):
        with tempfile.TemporaryDirectory() as tmp:
            report = Path(tmp) / 'zemax_report.html'
            zmx = Path(tmp) / 'caustic_project.zmx'
            report.write_text('ok', encoding='utf-8')
            zmx.write_text('zmx', encoding='utf-8')
            with patch.dict(os.environ, {'CAUSTIC_NO_OPEN': '1'}), \
                 patch.object(sys, 'platform', 'win32'), \
                 patch.object(os, 'startfile', create=True) as mock_open:
                builder.open_outputs(report, zmx, open_zmx=True)
                mock_open.assert_not_called()

    def test_build_saves_zmx_after_ray_trace_and_writes_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            here = Path(tmp)
            objects_dir = here / 'objects'
            out = here / 'trace_mock'
            out.mkdir()
            (here / 'caustic_lens.stl').write_bytes(b'stl-data')
            target = np.full((4, 4), 128, dtype='uint8')
            target[0, 0] = 255
            Image.fromarray(target).save(here / 'target.png')

            events = []
            types = SimpleNamespace(
                SourceEllipse='ELL', SourceRectangle='RECT',
                SourceFile='FILE', CADPartSTL='STL', DetectorRectangle='DET'
            )

            class Row:
                def __init__(self):
                    self.Type = None
                    self.ObjectData = SimpleNamespace()
                    self.MaterialCell = object()
                    self.XPosition = self.YPosition = self.ZPosition = 0.0
                    self.TiltAboutX = self.TiltAboutY = self.TiltAboutZ = 0.0
                def GetObjectTypeSettings(self, kind):
                    return SimpleNamespace(kind=kind, FileName1='')
                def ChangeType(self, settings):
                    self.Type = settings.kind

            rows = []
            class NCE:
                @property
                def NumberOfObjects(self):
                    return len(rows)
                def InsertNewObjectAt(self, idx):
                    rows.insert(idx - 1, Row())
                def GetObjectAt(self, idx):
                    return rows[idx - 1]
                def GetIndex(self, row, size, buf):
                    buf[0] = 1.54
                    return 1
                def GetDetectorData(self, obj, pixel, data):
                    return True, float(pixel)

            class TraceTool:
                Succeeded = True
                ErrorMessage = ''
                Progress = 0
                NumberOfCores = 1
                def __init__(self):
                    self._checks = 0
                def ClearDetectors(self, _): pass
                def Run(self):
                    events.append('trace')
                    self._checks = 1
                @property
                def IsRunning(self):
                    if self._checks > 0:
                        self._checks -= 1
                        self.Progress = 50
                        return True
                    self.Progress = 100
                    return False
                def WaitForCompletion(self): pass
                def Close(self): pass

            class FakeSys:
                def __init__(self):
                    self.TheApplication = SimpleNamespace(ObjectsDir=str(objects_dir))
                    self.NCE = NCE()
                    self.SystemData = SimpleNamespace(
                        Units=SimpleNamespace(),
                        Wavelengths=SimpleNamespace(
                            NumberOfWavelengths=1,
                            GetWavelength=lambda _: SimpleNamespace(Wavelength=0.5876),
                        ),
                    )
                    self.Tools = SimpleNamespace(OpenNSCRayTrace=lambda: TraceTool())
                def make_nonsequential(self): return True
                def new(self): pass
                def update_status(self): pass
                def save_as(self, path):
                    events.append(('save', Path(path).name))
                    Path(path).write_bytes(b'zmx')

            zp = SimpleNamespace(
                constants=SimpleNamespace(
                    SystemData=SimpleNamespace(
                        ZemaxSystemUnits=SimpleNamespace(Millimeters=0),
                        ZemaxSourceUnits=SimpleNamespace(Watts=0),
                    ),
                    Editors=SimpleNamespace(NCE=SimpleNamespace(ObjectType=types)),
                ),
                solvers=SimpleNamespace(material_model=lambda *args: None),
            )
            cfg = {
                'wavelengthNm': 532.0,
                'analysisRays': 100,
                'layoutRays': 10,
                'weightedSource': False,
                'shape': 'rect',
                'lensWidthMm': 50.0,
                'lensHeightMm': 50.0,
                'sourceZMm': -15.0,
                'refractiveIndex': 1.54,
                'targetOffsetXMm': 0.0,
                'targetOffsetYMm': 0.0,
                'focalLengthMm': 100.0,
                'targetWidthMm': 50.0,
                'targetHeightMm': 50.0,
                'detectorPixels': 4,
                'materialName': 'SLA_CLEAR',
            }
            with patch.object(builder, 'HERE', here), \
                 patch.dict(sys.modules, {'System': SimpleNamespace(Array={float: lambda n: [0.0] * n}, Double=float)}):
                builder.build(FakeSys(), zp, cfg, out, open_results=False)

            # Verify caustic_project.zmx is saved BEFORE and AFTER tracing
            self.assertEqual(events, [('save', 'caustic_project.zmx'), 'trace', ('save', 'caustic_project.zmx')])
            for name in ('caustic_project.zmx', 'zemax_detector.csv', 'zemax_detector.png',
                         'zemax_error.png', 'zemax_metrics.json', 'zemax_comparison.png',
                         'zemax_report.html'):
                self.assertTrue((out / name).is_file(), name)
            self.assertEqual((here / 'latest_trace.txt').read_text(encoding='utf-8').strip(), str(out))

    def test_build_reflective_mode_sets_mirror_and_tilts(self):
        with tempfile.TemporaryDirectory() as tmp:
            here = Path(tmp)
            objects_dir = here / 'objects'
            out = here / 'trace_mirror'
            out.mkdir()
            (here / 'caustic_lens.stl').write_bytes(b'stl-data')
            target = np.full((4, 4), 128, dtype='uint8')
            target[0, 0] = 255
            Image.fromarray(target).save(here / 'target.png')

            types = SimpleNamespace(
                SourceEllipse='ELL', SourceRectangle='RECT',
                SourcePoint='POINT', SourceFile='FILE',
                CADPartSTL='STL', DetectorRectangle='DET'
            )

            class Row:
                def __init__(self):
                    self.Type = None
                    self.Material = ''
                    self.ObjectData = SimpleNamespace()
                    self.MaterialCell = object()
                    self.XPosition = self.YPosition = self.ZPosition = 0.0
                    self.TiltAboutX = self.TiltAboutY = self.TiltAboutZ = 0.0
                def GetObjectTypeSettings(self, kind):
                    return SimpleNamespace(kind=kind, FileName1='')
                def ChangeType(self, settings):
                    self.Type = settings.kind

            rows = []
            class NCE:
                @property
                def NumberOfObjects(self): return len(rows)
                def InsertNewObjectAt(self, idx): rows.insert(idx - 1, Row())
                def GetObjectAt(self, idx): return rows[idx - 1]
                def GetDetectorData(self, obj, pixel, data): return True, float(pixel)

            class TraceTool:
                Succeeded = True
                ErrorMessage = ''
                def ClearDetectors(self, _): pass
                def RunAndWaitForCompletion(self): pass
                def Close(self): pass

            class FakeSys:
                def __init__(self):
                    self.TheApplication = SimpleNamespace(ObjectsDir=str(objects_dir))
                    self.NCE = NCE()
                    self.SystemData = SimpleNamespace(
                        Units=SimpleNamespace(),
                        Wavelengths=SimpleNamespace(
                            NumberOfWavelengths=1,
                            GetWavelength=lambda _: SimpleNamespace(Wavelength=0.532),
                        ),
                    )
                    self.Tools = SimpleNamespace(OpenNSCRayTrace=lambda: TraceTool())
                def make_nonsequential(self): return True
                def new(self): pass
                def update_status(self): pass
                def save_as(self, path): Path(path).write_bytes(b'zmx')

            zp = SimpleNamespace(
                constants=SimpleNamespace(
                    SystemData=SimpleNamespace(
                        ZemaxSystemUnits=SimpleNamespace(Millimeters=0),
                        ZemaxSourceUnits=SimpleNamespace(Watts=0),
                    ),
                    Editors=SimpleNamespace(NCE=SimpleNamespace(ObjectType=types)),
                ),
                solvers=SimpleNamespace(material_model=lambda *args: (_ for _ in ()).throw(AssertionError('mirror should not use MODEL glass'))),
            )
            cfg = {
                'opticalMode': 'reflective',
                'reflectAngleDeg': 30.0,
                'reflectAzimuthDeg': 0.0,
                'wavelengthNm': 532.0,
                'analysisRays': 100,
                'layoutRays': 10,
                'weightedSource': False,
                'sourceDistanceMm': 0.0,
                'shape': 'circle',
                'lensWidthMm': 50.0,
                'lensHeightMm': 50.0,
                'minThicknessMm': 5.0,
                'sourceZMm': -15.0,
                'refractiveIndex': 1.54,
                'targetOffsetXMm': 0.0,
                'targetOffsetYMm': 0.0,
                'focalLengthMm': 100.0,
                'targetWidthMm': 50.0,
                'targetHeightMm': 50.0,
                'detectorPixels': 4,
                'materialName': 'MIRROR',
            }
            with patch.object(builder, 'HERE', here):
                builder.build(FakeSys(), zp, cfg, out, open_results=False)

            src, mirror, det = rows
            self.assertEqual(src.Type, 'ELL')
            self.assertEqual((src.TiltAboutX, src.TiltAboutY, src.TiltAboutZ), (180.0, -30.0, 0.0))
            self.assertEqual(mirror.Material, 'MIRROR')
            self.assertAlmostEqual(det.XPosition, 50.0, places=5)
            self.assertAlmostEqual(det.YPosition, 0.0, places=5)
            self.assertAlmostEqual(det.ZPosition, 86.60254, places=4)
            self.assertAlmostEqual(det.TiltAboutX, 0.0, places=6)
            self.assertAlmostEqual(det.TiltAboutY, 30.0, places=6)
            self.assertAlmostEqual(det.TiltAboutZ, 0.0, places=6)

    def test_build_reflective_weighted_source_uses_source_file_at_origin(self):
        import struct
        with tempfile.TemporaryDirectory() as tmp:
            here = Path(tmp)
            objects_dir = here / 'objects'
            out = here / 'trace_mirror_src'
            out.mkdir()
            (here / 'caustic_lens.stl').write_bytes(b'stl-data')
            header = bytearray(208)
            struct.pack_into('<II', header, 0, 1010, 2)
            struct.pack_into('<I', header, 34 * 4, 4)
            rays = struct.pack('<7f7f', 0, 0, 50, 0.707, 0, -0.707, 0.5, 1, 1, 50, 0.707, 0, -0.707, 0.5)
            (here / 'detector_source.DAT').write_bytes(bytes(header) + rays)
            target = np.full((4, 4), 128, dtype='uint8')
            target[0, 0] = 255
            Image.fromarray(target).save(here / 'target.png')

            types = SimpleNamespace(
                SourceEllipse='ELL', SourceRectangle='RECT',
                SourcePoint='POINT', SourceFile='FILE',
                CADPartSTL='STL', DetectorRectangle='DET'
            )

            class Row:
                def __init__(self):
                    self.Type = None
                    self.Material = ''
                    self.ObjectData = SimpleNamespace()
                    self.MaterialCell = object()
                    self.XPosition = self.YPosition = self.ZPosition = 99.0
                    self.TiltAboutX = self.TiltAboutY = self.TiltAboutZ = 99.0
                def GetObjectTypeSettings(self, kind):
                    return SimpleNamespace(kind=kind, FileName1='')
                def ChangeType(self, settings):
                    self.Type = settings.kind

            rows = []
            class NCE:
                @property
                def NumberOfObjects(self): return len(rows)
                def InsertNewObjectAt(self, idx): rows.insert(idx - 1, Row())
                def GetObjectAt(self, idx): return rows[idx - 1]
                def GetDetectorData(self, obj, pixel, data): return True, float(pixel)

            class TraceTool:
                Succeeded = True
                ErrorMessage = ''
                def ClearDetectors(self, _): pass
                def RunAndWaitForCompletion(self): pass
                def Close(self): pass

            class FakeSys:
                def __init__(self):
                    self.TheApplication = SimpleNamespace(ObjectsDir=str(objects_dir))
                    self.NCE = NCE()
                    self.SystemData = SimpleNamespace(
                        Units=SimpleNamespace(),
                        Wavelengths=SimpleNamespace(
                            NumberOfWavelengths=1,
                            GetWavelength=lambda _: SimpleNamespace(Wavelength=0.532),
                        ),
                    )
                    self.Tools = SimpleNamespace(OpenNSCRayTrace=lambda: TraceTool())
                def make_nonsequential(self): return True
                def new(self): pass
                def update_status(self): pass
                def save_as(self, path): Path(path).write_bytes(b'zmx')

            zp = SimpleNamespace(
                constants=SimpleNamespace(
                    SystemData=SimpleNamespace(
                        ZemaxSystemUnits=SimpleNamespace(Millimeters=0),
                        ZemaxSourceUnits=SimpleNamespace(Watts=0),
                    ),
                    Editors=SimpleNamespace(NCE=SimpleNamespace(ObjectType=types)),
                ),
                solvers=SimpleNamespace(material_model=lambda *args: (_ for _ in ()).throw(AssertionError('mirror should not use MODEL glass'))),
            )
            cfg = {
                'opticalMode': 'reflective',
                'reflectAngleDeg': 45.0,
                'reflectAzimuthDeg': 90.0,
                'wavelengthNm': 532.0,
                'analysisRays': 2,
                'layoutRays': 2,
                'weightedSource': True,
                'sourceDistanceMm': 0.0,
                'shape': 'circle',
                'lensWidthMm': 50.0,
                'lensHeightMm': 50.0,
                'minThicknessMm': 5.0,
                'sourceZMm': 0.0,
                'refractiveIndex': 1.54,
                'targetOffsetXMm': 0.0,
                'targetOffsetYMm': 0.0,
                'focalLengthMm': 100.0,
                'targetWidthMm': 50.0,
                'targetHeightMm': 50.0,
                'detectorPixels': 4,
                'materialName': 'MIRROR',
            }
            with patch.object(builder, 'HERE', here):
                builder.build(FakeSys(), zp, cfg, out, open_results=False)

            src, mirror, det = rows
            self.assertEqual(src.Type, 'FILE')
            self.assertEqual((src.XPosition, src.YPosition, src.ZPosition), (0.0, 0.0, 0.0))
            self.assertEqual((src.TiltAboutX, src.TiltAboutY, src.TiltAboutZ), (0.0, 0.0, 0.0))
            self.assertEqual(mirror.Material, 'MIRROR')
            self.assertAlmostEqual(det.XPosition, 0.0, places=5)
            self.assertAlmostEqual(det.YPosition, 70.71068, places=4)
            self.assertAlmostEqual(det.ZPosition, 70.71068, places=4)
            self.assertAlmostEqual(det.TiltAboutX, -45.0, places=6)
            self.assertAlmostEqual(det.TiltAboutY, 0.0, places=6)
            self.assertAlmostEqual(det.TiltAboutZ, 0.0, places=6)


if __name__ == '__main__':
    unittest.main()
